module;

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <termios.h>
#include <unistd.h>

module chiz;

import std;

namespace chiz {

namespace {

// Async-signal-safe emergency restore state for fatal crashes (SIGABRT / SIGSEGV).
std::atomic<bool> g_emergency_active{false};
int g_emergency_in_fd = STDIN_FILENO;
int g_emergency_out_fd = STDOUT_FILENO;
struct termios g_emergency_termios{};
constexpr char kEmergencyRestoreSeq[] =
    "\x1b[<u"
    "\x1b[?1004l"
    "\x1b[?2004l"
    "\x1b[?1000;1002;1003;1006l"
    "\x1b[?25h"
    "\x1b[?1049l"
    "\x1b[0m";

void emergency_signal_handler(int sig) noexcept {
    if (g_emergency_active.exchange(false, std::memory_order_acq_rel)) {
        (void)::tcsetattr(g_emergency_in_fd, TCSANOW, &g_emergency_termios);
        const auto written = ::write(
            g_emergency_out_fd,
            kEmergencyRestoreSeq,
            sizeof(kEmergencyRestoreSeq) - 1uz
        );
        (void)written;
    }
    ::signal(sig, SIG_DFL);
    ::raise(sig);
}

[[nodiscard]] bool env_contains(const char* name, std::string_view needle) noexcept {
    const char* val = std::getenv(name);
    if (val == nullptr) {
        return false;
    }
    return std::string_view{val}.find(needle) != std::string_view::npos;
}

[[nodiscard]] Capabilities detect_capabilities(const TerminalConfig& config) noexcept {
    Capabilities caps{};
    caps.synchronized_output = true;
    caps.hyperlinks = true;
    caps.kitty_keyboard = config.kitty_keyboard;

    if (env_contains("COLORTERM", "truecolor") || env_contains("COLORTERM", "24bit")) {
        caps.colors = ColorSupport::TrueColor;
    } else if (env_contains("TERM", "256color")) {
        caps.colors = ColorSupport::Ansi256;
    } else if (env_contains("TERM", "dumb")) {
        caps.colors = ColorSupport::None;
    } else {
        caps.colors = ColorSupport::Ansi16;
    }
    return caps;
}

[[nodiscard]] constexpr bool is_would_block(int err) noexcept {
#if EAGAIN == EWOULDBLOCK
    return err == EAGAIN;
#else
    return err == EAGAIN || err == EWOULDBLOCK;
#endif
}

[[nodiscard]] Result<void> write_fd_all(int fd, std::string_view data) {
    const char* ptr = data.data();
    std::size_t remaining = data.size();

    while (remaining > 0) {
        const ssize_t n = ::write(fd, ptr, remaining);
        if (n > 0) {
            ptr += n;
            remaining -= static_cast<std::size_t>(n);
            continue;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0 && is_would_block(errno)) {
            struct pollfd pfd{.fd = fd, .events = POLLOUT, .revents = 0};
            (void)::poll(&pfd, 1, 50);
            continue;
        }
        return make_error(ErrorCode::IoError, "write() to terminal failed", errno);
    }
    return {};
}

[[nodiscard]] Result<Size> ioctl_query_size(int fd) {
    struct winsize ws{};
    if (::ioctl(fd, TIOCGWINSZ, &ws) == -1) {
        return make_error(ErrorCode::IoError, "ioctl(TIOCGWINSZ) failed", errno);
    }
    return Size{ws.ws_col, ws.ws_row};
}

void close_if_valid(int& fd) noexcept {
    if (fd >= 0) {
        ::close(fd);
        fd = -1;
    }
}

enum class EpollTag : std::uint64_t {
    Stdin = 1,
    Signal = 2,
    Event = 3,
    Timer = 4,
};

} // namespace

struct LinuxBackend::Impl {
    TerminalConfig config{};
    Capabilities caps{};
    Size cached_size{};

    int in_fd = STDIN_FILENO;
    int out_fd = STDOUT_FILENO;
    int epoll_fd = -1;
    int signal_fd = -1;
    int event_fd = -1;
    int timer_fd = -1;

    struct termios orig_termios{};
    bool raw_mode_active = false;
    int orig_in_flags = -1;
    bool sigmask_active = false;
    sigset_t orig_sigmask{};
    bool terminal_modes_entered = false;

    void cleanup() noexcept {
        if (terminal_modes_entered) {
            std::string seq;
            if (config.kitty_keyboard)   seq.append("\x1b[<u");
            if (config.focus_events)     seq.append("\x1b[?1004l");
            if (config.bracketed_paste)  seq.append("\x1b[?2004l");
            if (config.mouse_capture)    seq.append("\x1b[?1000;1002;1003;1006l");
            if (config.hide_cursor)      seq.append("\x1b[?25h");
            if (config.alternate_screen) seq.append("\x1b[?1049l");
            seq.append("\x1b[0m");
            (void)write_fd_all(out_fd, seq);
            terminal_modes_entered = false;
        }

        g_emergency_active.store(false, std::memory_order_release);

        if (raw_mode_active) {
            (void)::tcsetattr(in_fd, TCSAFLUSH, &orig_termios);
            raw_mode_active = false;
        }

        if (orig_in_flags >= 0) {
            (void)::fcntl(in_fd, F_SETFL, orig_in_flags);
            orig_in_flags = -1;
        }

        close_if_valid(timer_fd);
        close_if_valid(event_fd);
        close_if_valid(signal_fd);
        close_if_valid(epoll_fd);

        if (sigmask_active) {
            (void)::sigprocmask(SIG_SETMASK, &orig_sigmask, nullptr);
            sigmask_active = false;
        }
    }

    ~Impl() {
        cleanup();
    }
};

LinuxBackend::LinuxBackend(std::unique_ptr<Impl> impl) noexcept
    : impl_{std::move(impl)} {}

LinuxBackend::LinuxBackend(LinuxBackend&&) noexcept = default;
LinuxBackend& LinuxBackend::operator=(LinuxBackend&&) noexcept = default;
LinuxBackend::~LinuxBackend() = default;

Result<LinuxBackend> LinuxBackend::open(TerminalConfig config) {
    if (::isatty(STDIN_FILENO) == 0 || ::isatty(STDOUT_FILENO) == 0) {
        return make_error(
            ErrorCode::TerminalNotTty,
            "stdin and stdout must be connected to a TTY"
        );
    }

    auto impl = std::make_unique<Impl>();
    impl->config = config;
    impl->caps = detect_capabilities(config);

    // 1. Save termios & enter raw mode
    if (::tcgetattr(impl->in_fd, &impl->orig_termios) == -1) {
        return make_error(ErrorCode::IoError, "tcgetattr() failed", errno);
    }

    struct termios raw = impl->orig_termios;
    ::cfmakeraw(&raw);
    // VMIN=1 with O_NONBLOCK ensures empty reads return -1/EAGAIN rather than 0 (false EOF).
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;

    if (::tcsetattr(impl->in_fd, TCSAFLUSH, &raw) == -1) {
        return make_error(ErrorCode::IoError, "tcsetattr() raw mode failed", errno);
    }
    impl->raw_mode_active = true;

    // Register crash-safe emergency restore
    g_emergency_in_fd = impl->in_fd;
    g_emergency_out_fd = impl->out_fd;
    g_emergency_termios = impl->orig_termios;
    g_emergency_active.store(true, std::memory_order_release);
    ::signal(SIGABRT, emergency_signal_handler);
    ::signal(SIGSEGV, emergency_signal_handler);

    // 2. Non-blocking stdin
    impl->orig_in_flags = ::fcntl(impl->in_fd, F_GETFL, 0);
    if (impl->orig_in_flags == -1 ||
        ::fcntl(impl->in_fd, F_SETFL, impl->orig_in_flags | O_NONBLOCK) == -1) {
        return make_error(ErrorCode::IoError, "fcntl(O_NONBLOCK) on stdin failed", errno);
    }

    // 3. Initial window size
    auto sz = ioctl_query_size(impl->out_fd);
    if (!sz) {
        return std::unexpected{std::move(sz.error())};
    }
    impl->cached_size = *sz;

    // 4. Block SIGWINCH / SIGINT / SIGTERM and receive them cleanly via signalfd
    sigset_t mask{};
    sigemptyset(&mask);
    sigaddset(&mask, SIGWINCH);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    if (::sigprocmask(SIG_BLOCK, &mask, &impl->orig_sigmask) == -1) {
        return make_error(ErrorCode::SignalError, "sigprocmask() failed", errno);
    }
    impl->sigmask_active = true;

    impl->signal_fd = ::signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
    if (impl->signal_fd == -1) {
        return make_error(ErrorCode::SignalError, "signalfd() failed", errno);
    }

    // 5. Create eventfd (async wakeups) & timerfd (periodic ticks)
    impl->event_fd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (impl->event_fd == -1) {
        return make_error(ErrorCode::EpollError, "eventfd() failed", errno);
    }

    impl->timer_fd = ::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (impl->timer_fd == -1) {
        return make_error(ErrorCode::EpollError, "timerfd_create() failed", errno);
    }

    // 6. Create epoll instance and register all 4 fds
    impl->epoll_fd = ::epoll_create1(EPOLL_CLOEXEC);
    if (impl->epoll_fd == -1) {
        return make_error(ErrorCode::EpollError, "epoll_create1() failed", errno);
    }

    const auto add_epoll = [&](int fd, EpollTag tag) -> Result<void> {
        struct epoll_event ev{};
        ev.events = EPOLLIN;
        ev.data.u64 = std::to_underlying(tag);
        if (::epoll_ctl(impl->epoll_fd, EPOLL_CTL_ADD, fd, &ev) == -1) {
            return make_error(ErrorCode::EpollError, "epoll_ctl(ADD) failed", errno);
        }
        return {};
    };

    if (auto r = add_epoll(impl->in_fd, EpollTag::Stdin); !r) return std::unexpected{std::move(r.error())};
    if (auto r = add_epoll(impl->signal_fd, EpollTag::Signal); !r) return std::unexpected{std::move(r.error())};
    if (auto r = add_epoll(impl->event_fd, EpollTag::Event); !r) return std::unexpected{std::move(r.error())};
    if (auto r = add_epoll(impl->timer_fd, EpollTag::Timer); !r) return std::unexpected{std::move(r.error())};

    // 7. Enter configured terminal modes
    std::string enter_seq;
    if (config.alternate_screen) enter_seq.append("\x1b[?1049h");
    if (config.hide_cursor)      enter_seq.append("\x1b[?25l");
    if (config.mouse_capture)    enter_seq.append("\x1b[?1000;1002;1003;1006h");
    if (config.bracketed_paste)  enter_seq.append("\x1b[?2004h");
    if (config.focus_events)     enter_seq.append("\x1b[?1004h");
    if (config.kitty_keyboard)   enter_seq.append("\x1b[>1u");

    if (!enter_seq.empty()) {
        if (auto r = write_fd_all(impl->out_fd, enter_seq); !r) {
            return std::unexpected{std::move(r.error())};
        }
        impl->terminal_modes_entered = true;
    }

    return LinuxBackend{std::move(impl)};
}

Size LinuxBackend::size() const noexcept {
    return impl_ ? impl_->cached_size : Size{};
}

Capabilities LinuxBackend::capabilities() const noexcept {
    return impl_ ? impl_->caps : Capabilities{};
}

Result<void> LinuxBackend::write_all(std::string_view data) {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }
    return write_fd_all(impl_->out_fd, data);
}

Result<Size> LinuxBackend::query_size() {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }
    auto res = ioctl_query_size(impl_->out_fd);
    if (res) {
        impl_->cached_size = *res;
    }
    return res;
}

Result<std::optional<Point>> LinuxBackend::query_cursor_position(
    VtParser& parser,
    std::vector<Event>& buffered_events,
    std::chrono::milliseconds timeout
) {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }

    parser.set_expect_cpr(true);
    if (auto w = write_fd_all(impl_->out_fd, format_dsr_cursor_query()); !w) {
        parser.set_expect_cpr(false);
        return std::unexpected{std::move(w.error())};
    }

    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::optional<Point> result{};

    while (!result.has_value()) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            break;
        }
        const auto rem_ms = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count()
        );
        struct pollfd pfd{.fd = impl_->in_fd, .events = POLLIN, .revents = 0};
        const int pr = ::poll(&pfd, 1, std::max(rem_ms, 1));
        if (pr <= 0) {
            if (pr < 0 && errno == EINTR) continue;
            break;
        }

        std::array<char, 256> buf{};
        while (true) {
            const ssize_t n = ::read(impl_->in_fd, buf.data(), buf.size());
            if (n > 0) {
                parser.feed(std::string_view{buf.data(), static_cast<std::size_t>(n)}, buffered_events);
                for (const auto& resp : parser.take_responses()) {
                    if (resp.kind == TerminalResponse::Kind::CursorPosition) {
                        result = resp.position;
                    }
                }
                continue;
            }
            if (n < 0 && errno == EINTR) continue;
            break;
        }
    }

    parser.set_expect_cpr(false);
    return result;
}

Result<TerminalColors> LinuxBackend::query_terminal_colors(
    VtParser& parser,
    std::vector<Event>& buffered_events,
    std::chrono::milliseconds timeout
) {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }

    const std::string query = format_osc_color_query(10) + format_osc_color_query(11);
    if (auto w = write_fd_all(impl_->out_fd, query); !w) {
        return std::unexpected{std::move(w.error())};
    }

    const auto deadline = std::chrono::steady_clock::now() + timeout;
    TerminalColors colors{};

    while (!colors.foreground.has_value() || !colors.background.has_value()) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            break;
        }
        const auto rem_ms = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count()
        );
        struct pollfd pfd{.fd = impl_->in_fd, .events = POLLIN, .revents = 0};
        const int pr = ::poll(&pfd, 1, std::max(rem_ms, 1));
        if (pr <= 0) {
            if (pr < 0 && errno == EINTR) continue;
            break;
        }

        std::array<char, 512> buf{};
        while (true) {
            const ssize_t n = ::read(impl_->in_fd, buf.data(), buf.size());
            if (n > 0) {
                parser.feed(std::string_view{buf.data(), static_cast<std::size_t>(n)}, buffered_events);
                for (const auto& resp : parser.take_responses()) {
                    if (resp.kind == TerminalResponse::Kind::ForegroundColor) {
                        colors.foreground = resp.color;
                    } else if (resp.kind == TerminalResponse::Kind::BackgroundColor) {
                        colors.background = resp.color;
                    }
                }
                continue;
            }
            if (n < 0 && errno == EINTR) continue;
            break;
        }
    }

    return colors;
}

Result<std::uint16_t> LinuxBackend::prepare_inline_region(
    std::uint16_t height,
    VtParser& parser,
    std::vector<Event>& buffered_events
) {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }

    const Size sz = impl_->cached_size;
    if (sz.height == 0) {
        return std::uint16_t{0};
    }

    const std::uint16_t clamped_h = std::clamp<std::uint16_t>(height, 1, sz.height);
    auto pos_res = query_cursor_position(parser, buffered_events);
    if (!pos_res) {
        return std::unexpected{std::move(pos_res.error())};
    }

    std::uint16_t start_row = 0;
    std::uint16_t start_col = 0;
    if (pos_res->has_value()) {
        start_row = static_cast<std::uint16_t>(std::max<std::int16_t>(0, (*pos_res)->y));
        start_col = static_cast<std::uint16_t>(std::max<std::int16_t>(0, (*pos_res)->x));
    }

    std::string reserve;
    if (start_col > 0) {
        reserve.append("\r\n");
        if (start_row + 1U < sz.height) {
            ++start_row;
        }
    }

    // Reserve (clamped_h - 1) rows below so the terminal scrolls up if near bottom.
    for (std::uint16_t i = 1; i < clamped_h; ++i) {
        reserve.append("\r\n");
    }

    if (!reserve.empty()) {
        if (auto w = write_fd_all(impl_->out_fd, reserve); !w) {
            return std::unexpected{std::move(w.error())};
        }
    }

    const std::uint16_t max_origin = static_cast<std::uint16_t>(sz.height - clamped_h);
    const std::uint16_t origin_row = std::min(start_row, max_origin);
    return origin_row;
}

Result<void> LinuxBackend::finish_inline_region(
    std::uint16_t origin_row,
    std::uint16_t height,
    bool clear_region
) {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }

    if (clear_region) {
        const std::string seq = std::format("\x1b[{};1H\x1b[0J", static_cast<std::uint32_t>(origin_row) + 1U);
        return write_fd_all(impl_->out_fd, seq);
    }

    const std::uint32_t end_row = static_cast<std::uint32_t>(origin_row) + height;
    if (end_row < impl_->cached_size.height) {
        const std::string seq = std::format("\x1b[{};1H", end_row + 1U);
        return write_fd_all(impl_->out_fd, seq);
    }
    const std::string seq = std::format("\x1b[{};1H\r\n", static_cast<std::uint32_t>(impl_->cached_size.height));
    return write_fd_all(impl_->out_fd, seq);
}

Result<void> LinuxBackend::set_tick_interval(std::optional<std::chrono::milliseconds> interval) {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }

    struct itimerspec spec{};
    if (interval.has_value() && interval->count() > 0) {
        const auto ms = interval->count();
        const auto sec = ms / 1000;
        const auto nsec = (ms % 1000) * 1'000'000;
        spec.it_value.tv_sec = sec;
        spec.it_value.tv_nsec = nsec;
        spec.it_interval.tv_sec = sec;
        spec.it_interval.tv_nsec = nsec;
    }

    if (::timerfd_settime(impl_->timer_fd, 0, &spec, nullptr) == -1) {
        return make_error(ErrorCode::EpollError, "timerfd_settime() failed", errno);
    }
    return {};
}

void LinuxBackend::wake() noexcept {
    if (!impl_ || impl_->event_fd < 0) {
        return;
    }
    const std::uint64_t one = 1;
    const auto written = ::write(impl_->event_fd, &one, sizeof(one));
    (void)written;
}

Result<PollResult> LinuxBackend::poll_events(
    VtParser& parser,
    std::vector<Event>& out,
    std::optional<std::chrono::milliseconds> timeout
) {
    if (!impl_) {
        return make_error(ErrorCode::InvalidState, "LinuxBackend is closed");
    }

    int timeout_ms = -1;
    if (timeout.has_value()) {
        timeout_ms = static_cast<int>(std::clamp<std::int64_t>(
            timeout->count(), 0, std::numeric_limits<int>::max()
        ));
    }

    // Cap wait time to escape_timeout whenever a lone ESC byte is waiting for disambiguation.
    if (parser.has_pending_escape()) {
        const int esc_ms = static_cast<int>(std::max<std::int64_t>(
            1, impl_->config.escape_timeout.count()
        ));
        timeout_ms = (timeout_ms < 0) ? esc_ms : std::min(timeout_ms, esc_ms);
    }

    std::array<struct epoll_event, 8> events{};
    int ready = 0;
    do {
        ready = ::epoll_wait(
            impl_->epoll_fd,
            events.data(),
            static_cast<int>(events.size()),
            timeout_ms
        );
    } while (ready == -1 && errno == EINTR);

    if (ready == -1) {
        return make_error(ErrorCode::EpollError, "epoll_wait() failed", errno);
    }

    PollResult result{};
    if (ready == 0) {
        if (parser.has_pending_escape()) {
            parser.flush_pending_escape(out);
        }
        return result;
    }

    bool stdin_read = false;

    for (int i = 0; i < ready; ++i) {
        const auto tag = static_cast<EpollTag>(events[static_cast<std::size_t>(i)].data.u64);
        switch (tag) {
            case EpollTag::Stdin: {
                std::array<char, 4096> buf{};
                while (true) {
                    const ssize_t n = ::read(impl_->in_fd, buf.data(), buf.size());
                    if (n > 0) {
                        stdin_read = true;
                        parser.feed(std::string_view{buf.data(), static_cast<std::size_t>(n)}, out);
                        continue;
                    }
                    if (n < 0 && errno == EINTR) {
                        continue;
                    }
                    if (n < 0 && is_would_block(errno)) {
                        break;
                    }
                    if (n == 0) {
                        result.interrupted = true;
                        break;
                    }
                    return make_error(ErrorCode::IoError, "read() from stdin failed", errno);
                }
                break;
            }

            case EpollTag::Signal: {
                struct signalfd_siginfo info{};
                while (::read(impl_->signal_fd, &info, sizeof(info)) == sizeof(info)) {
                    if (info.ssi_signo == SIGWINCH) {
                        if (auto sz = query_size(); sz) {
                            out.emplace_back(ResizeEvent{*sz});
                        }
                    } else if (info.ssi_signo == SIGINT || info.ssi_signo == SIGTERM) {
                        result.interrupted = true;
                    }
                }
                break;
            }

            case EpollTag::Event: {
                std::uint64_t counter = 0;
                while (::read(impl_->event_fd, &counter, sizeof(counter)) == sizeof(counter)) {
                    result.async_woken = true;
                }
                break;
            }

            case EpollTag::Timer: {
                std::uint64_t expirations = 0;
                while (::read(impl_->timer_fd, &expirations, sizeof(expirations)) == sizeof(expirations)) {
                    if (expirations > 0) {
                        out.emplace_back(TickEvent{expirations});
                    }
                }
                break;
            }
        }
    }

    if (!stdin_read && parser.has_pending_escape()) {
        parser.flush_pending_escape(out);
    }

    return result;
}

} // namespace chiz

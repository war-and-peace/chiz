export module chiz:terminal.linux;

import std;
import :core.error;
import :core.geometry;
import :terminal.backend;
import :input.event;
import :input.parser;

export namespace chiz {

struct TerminalConfig {
    bool alternate_screen = true;
    bool hide_cursor = true;
    bool mouse_capture = true;
    bool bracketed_paste = true;
    bool focus_events = true;
    bool kitty_keyboard = true;
    std::chrono::milliseconds escape_timeout{25};
};

struct PollResult {
    bool interrupted = false; // True when SIGINT or SIGTERM was received
    bool async_woken = false; // True when wake() signaled the eventfd
};

/// Linux terminal backend using termios raw mode, ioctl(TIOCGWINSZ), and epoll
/// multiplexing stdin, signalfd (SIGWINCH/SIGINT/SIGTERM), eventfd, and timerfd.
/// Satisfies TerminalBackend and restores terminal state automatically via RAII.
class LinuxBackend {
public:
    /// Opens the controlling terminal (stdin/stdout) in raw mode with RAII restoration.
    [[nodiscard]] static Result<LinuxBackend> open(TerminalConfig config = {});

    LinuxBackend(LinuxBackend&&) noexcept;
    LinuxBackend& operator=(LinuxBackend&&) noexcept;
    LinuxBackend(const LinuxBackend&) = delete;
    LinuxBackend& operator=(const LinuxBackend&) = delete;
    ~LinuxBackend();

    [[nodiscard]] Size size() const noexcept;
    [[nodiscard]] Capabilities capabilities() const noexcept;
    [[nodiscard]] Result<void> write_all(std::string_view data);

    /// Queries the live terminal dimensions via ioctl(TIOCGWINSZ) and updates cached size.
    [[nodiscard]] Result<Size> query_size();

    /// Arms or disarms the kernel timerfd for periodic TickEvents.
    [[nodiscard]] Result<void> set_tick_interval(
        std::optional<std::chrono::milliseconds> interval
    );

    /// Thread-safe wakeup of an in-progress poll_events() call via eventfd.
    void wake() noexcept;

    /// Blocks in epoll_wait (up to `timeout`, or indefinitely if nullopt), reads stdin/signals/
    /// timers/eventfd, feeds `parser`, and appends decoded events to `out`.
    [[nodiscard]] Result<PollResult> poll_events(
        VtParser& parser,
        std::vector<Event>& out,
        std::optional<std::chrono::milliseconds> timeout = std::nullopt
    );

private:
    struct Impl;
    explicit LinuxBackend(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> impl_{};
};

static_assert(TerminalBackend<LinuxBackend>);

} // namespace chiz

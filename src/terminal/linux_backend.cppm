export module chiz:terminal.linux;

import std;
import :core.error;
import :core.geometry;
import :terminal.backend;
import :terminal.osc;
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

    /// Queries the current 0-based cursor position via DSR (`\x1b[6n`).
    /// Any user input arriving during the query is preserved in `buffered_events`.
    [[nodiscard]] Result<std::optional<Point>> query_cursor_position(
        VtParser& parser,
        std::vector<Event>& buffered_events,
        std::chrono::milliseconds timeout = std::chrono::milliseconds{80}
    );

    /// Queries terminal foreground/background colors via OSC 10/11 (`\x1b]10;?\x1b\\`, `\x1b]11;?\x1b\\`).
    [[nodiscard]] Result<TerminalColors> query_terminal_colors(
        VtParser& parser,
        std::vector<Event>& buffered_events,
        std::chrono::milliseconds timeout = std::chrono::milliseconds{80}
    );

    /// Reserves `height` lines below the current cursor on the main screen (preserving scrollback)
    /// and returns the 0-based anchored origin row for DiffRenderer::set_origin_row().
    [[nodiscard]] Result<std::uint16_t> prepare_inline_region(
        std::uint16_t height,
        VtParser& parser,
        std::vector<Event>& buffered_events
    );

    /// Finalizes an inline viewport region on exit (either clearing it or positioning cursor below).
    [[nodiscard]] Result<void> finish_inline_region(
        std::uint16_t origin_row,
        std::uint16_t height,
        bool clear_region
    );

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

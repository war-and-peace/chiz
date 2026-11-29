export module chiz:input.parser;

import std;
import :input.event;

export namespace chiz {

/// Incremental, allocation-minimal VT/ANSI input state machine.
/// Handles split reads across syscalls, UTF-8, CSI/SS3 keys, Kitty Keyboard Protocol (CSI u),
/// SGR-1006 mouse tracking, focus events, bracketed paste, and ESC timeout disambiguation.
class VtParser {
public:
    /// Feeds raw bytes read from the terminal and appends decoded events to `out`.
    void feed(std::string_view bytes, std::vector<Event>& out);

    /// Returns true if a standalone ESC byte is waiting for a follow-up byte or timeout.
    [[nodiscard]] bool has_pending_escape() const noexcept {
        return state_ == State::EscapePending;
    }

    /// Emits a standalone Escape key if an ESC byte has been pending past the timeout.
    void flush_pending_escape(std::vector<Event>& out);

    /// Resets all parser state (e.g., after terminal reset).
    void reset() noexcept;

private:
    enum class State : std::uint8_t {
        Ground,
        Utf8,
        EscapePending,
        Csi,
        Ss3,
        BracketedPaste,
    };

    void handle_ground_byte(std::uint8_t byte, std::vector<Event>& out);
    void emit_control_byte(std::uint8_t byte, KeyModifiers extra_mods, std::vector<Event>& out);
    void dispatch_csi(char final_byte, std::vector<Event>& out);
    void dispatch_sgr_mouse(char final_byte, std::vector<Event>& out);
    void dispatch_kitty_key(std::vector<Event>& out);
    void dispatch_ss3(char final_byte, std::vector<Event>& out);

    State state_ = State::Ground;
    bool pending_alt_ = false;
    std::array<std::uint8_t, 4> utf8_buf_{};
    std::uint8_t utf8_len_ = 0;
    std::uint8_t utf8_expected_ = 0;
    std::string csi_buf_{};
    std::string paste_buf_{};
};

} // namespace chiz

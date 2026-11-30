export module chiz:input.parser;

import std;
import :core.geometry;
import :core.color;
import :input.event;

export namespace chiz {

/// Terminal query responses decoded by VtParser without polluting user KeyEvents.
struct TerminalResponse {
    enum class Kind : std::uint8_t {
        CursorPosition,   // CPR: \x1b[row;colR (0-based in `position`)
        ForegroundColor,  // OSC 10 reply
        BackgroundColor,  // OSC 11 reply
    };

    Kind kind = Kind::CursorPosition;
    Point position{};
    Color color = Color::reset();

    [[nodiscard]] constexpr bool operator==(const TerminalResponse&) const noexcept = default;
};

/// Incremental, allocation-minimal VT/ANSI input state machine.
/// Handles split reads across syscalls, UTF-8, CSI/SS3 keys, Kitty Keyboard Protocol (CSI u),
/// SGR-1006 mouse tracking, focus events, bracketed paste, OSC 10/11 & CPR query responses,
/// and ESC timeout disambiguation.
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

    /// Enables disambiguating `\x1b[1;colR` as a Cursor Position Report during a DSR 6n query.
    void set_expect_cpr(bool expect) noexcept {
        expect_cpr_ = expect;
    }

    /// Extracts any terminal query responses (OSC 10/11, CPR) decoded since the last call.
    [[nodiscard]] std::vector<TerminalResponse> take_responses() noexcept {
        return std::move(responses_);
    }

    /// Resets all parser state (e.g., after terminal reset).
    void reset() noexcept;

private:
    enum class State : std::uint8_t {
        Ground,
        Utf8,
        EscapePending,
        Csi,
        Ss3,
        Osc,
        OscEscape,
        BracketedPaste,
    };

    void handle_ground_byte(std::uint8_t byte, std::vector<Event>& out);
    void emit_control_byte(std::uint8_t byte, KeyModifiers extra_mods, std::vector<Event>& out);
    void dispatch_csi(char final_byte, std::vector<Event>& out);
    void dispatch_sgr_mouse(char final_byte, std::vector<Event>& out);
    void dispatch_kitty_key(std::vector<Event>& out);
    void dispatch_ss3(char final_byte, std::vector<Event>& out);
    void dispatch_osc();

    State state_ = State::Ground;
    bool pending_alt_ = false;
    bool expect_cpr_ = false;
    std::array<std::uint8_t, 4> utf8_buf_{};
    std::uint8_t utf8_len_ = 0;
    std::uint8_t utf8_expected_ = 0;
    std::string csi_buf_{};
    std::string osc_buf_{};
    std::string paste_buf_{};
    std::vector<TerminalResponse> responses_{};
};

} // namespace chiz

export module chiz:input.event;

import std;
import :core.geometry;

export namespace chiz {

enum class KeyCode : std::uint16_t {
    Unknown = 0,
    Char,
    Enter,
    Tab,
    BackTab,
    Backspace,
    Escape,
    Up,
    Down,
    Left,
    Right,
    Home,
    End,
    PageUp,
    PageDown,
    Insert,
    Delete,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
};

[[nodiscard]] constexpr std::string_view to_string(KeyCode code) noexcept {
    switch (code) {
        case KeyCode::Unknown:   return "Unknown";
        case KeyCode::Char:      return "Char";
        case KeyCode::Enter:     return "Enter";
        case KeyCode::Tab:       return "Tab";
        case KeyCode::BackTab:   return "BackTab";
        case KeyCode::Backspace: return "Backspace";
        case KeyCode::Escape:    return "Escape";
        case KeyCode::Up:        return "Up";
        case KeyCode::Down:      return "Down";
        case KeyCode::Left:      return "Left";
        case KeyCode::Right:     return "Right";
        case KeyCode::Home:      return "Home";
        case KeyCode::End:       return "End";
        case KeyCode::PageUp:    return "PageUp";
        case KeyCode::PageDown:  return "PageDown";
        case KeyCode::Insert:    return "Insert";
        case KeyCode::Delete:    return "Delete";
        case KeyCode::F1:        return "F1";
        case KeyCode::F2:        return "F2";
        case KeyCode::F3:        return "F3";
        case KeyCode::F4:        return "F4";
        case KeyCode::F5:        return "F5";
        case KeyCode::F6:        return "F6";
        case KeyCode::F7:        return "F7";
        case KeyCode::F8:        return "F8";
        case KeyCode::F9:        return "F9";
        case KeyCode::F10:       return "F10";
        case KeyCode::F11:       return "F11";
        case KeyCode::F12:       return "F12";
    }
    std::unreachable();
}

enum class KeyModifiers : std::uint8_t {
    None  = 0,
    Shift = 1U << 0U,
    Alt   = 1U << 1U,
    Ctrl  = 1U << 2U,
    Super = 1U << 3U,
};

[[nodiscard]] constexpr KeyModifiers operator|(KeyModifiers lhs, KeyModifiers rhs) noexcept {
    return static_cast<KeyModifiers>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr KeyModifiers operator&(KeyModifiers lhs, KeyModifiers rhs) noexcept {
    return static_cast<KeyModifiers>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

constexpr KeyModifiers& operator|=(KeyModifiers& lhs, KeyModifiers rhs) noexcept {
    lhs = lhs | rhs;
    return lhs;
}

[[nodiscard]] constexpr bool has_modifier(KeyModifiers mask, KeyModifiers flag) noexcept {
    return std::to_underlying(mask & flag) != 0;
}

enum class KeyEventKind : std::uint8_t {
    Press = 0,
    Repeat = 1,
    Release = 2,
};

struct KeyEvent {
    KeyCode code = KeyCode::Unknown;
    char32_t codepoint = U'\0';
    KeyModifiers modifiers = KeyModifiers::None;
    KeyEventKind kind = KeyEventKind::Press;

    [[nodiscard]] constexpr bool is_char(char32_t ch) const noexcept {
        return code == KeyCode::Char && codepoint == ch && modifiers == KeyModifiers::None;
    }

    [[nodiscard]] constexpr bool is_ctrl(char32_t ch) const noexcept {
        return code == KeyCode::Char
            && codepoint == ch
            && has_modifier(modifiers, KeyModifiers::Ctrl);
    }

    [[nodiscard]] constexpr bool operator==(const KeyEvent&) const noexcept = default;
};

enum class MouseButton : std::uint8_t {
    None = 0,
    Left,
    Middle,
    Right,
};

enum class MouseEventKind : std::uint8_t {
    Down,
    Up,
    Drag,
    Move,
    ScrollUp,
    ScrollDown,
    ScrollLeft,
    ScrollRight,
};

struct MouseEvent {
    Point position{};
    MouseButton button = MouseButton::None;
    MouseEventKind kind = MouseEventKind::Move;
    KeyModifiers modifiers = KeyModifiers::None;

    [[nodiscard]] constexpr bool operator==(const MouseEvent&) const noexcept = default;
};

struct ResizeEvent {
    Size size{};

    [[nodiscard]] constexpr bool operator==(const ResizeEvent&) const noexcept = default;
};

struct PasteEvent {
    std::string text{};

    [[nodiscard]] bool operator==(const PasteEvent&) const = default;
};

struct FocusEvent {
    bool gained = true;

    [[nodiscard]] constexpr bool operator==(const FocusEvent&) const noexcept = default;
};

struct TickEvent {
    std::uint64_t count = 1;

    [[nodiscard]] constexpr bool operator==(const TickEvent&) const noexcept = default;
};

using Event = std::variant<
    KeyEvent,
    MouseEvent,
    ResizeEvent,
    PasteEvent,
    FocusEvent,
    TickEvent
>;

/// Encodes a single Unicode codepoint into UTF-8 (for formatting / text input).
[[nodiscard]] inline std::string encode_utf8(char32_t cp) {
    std::string out;
    if (cp <= 0x7FU) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFU) {
        out.push_back(static_cast<char>(0xC0U | (cp >> 6U)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else if (cp <= 0xFFFFU) {
        out.push_back(static_cast<char>(0xE0U | (cp >> 12U)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else if (cp <= 0x10FFFFU) {
        out.push_back(static_cast<char>(0xF0U | (cp >> 18U)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 12U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    }
    return out;
}

} // namespace chiz

template <>
struct std::formatter<chiz::KeyEvent> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

    auto format(const chiz::KeyEvent& ev, std::format_context& ctx) const {
        auto out = ctx.out();
        if (chiz::has_modifier(ev.modifiers, chiz::KeyModifiers::Ctrl))  out = std::format_to(out, "Ctrl+");
        if (chiz::has_modifier(ev.modifiers, chiz::KeyModifiers::Alt))   out = std::format_to(out, "Alt+");
        if (chiz::has_modifier(ev.modifiers, chiz::KeyModifiers::Shift)) out = std::format_to(out, "Shift+");
        if (chiz::has_modifier(ev.modifiers, chiz::KeyModifiers::Super)) out = std::format_to(out, "Super+");

        if (ev.code == chiz::KeyCode::Char) {
            if (ev.codepoint == U' ') {
                out = std::format_to(out, "Space");
            } else {
                out = std::format_to(out, "'{}'", chiz::encode_utf8(ev.codepoint));
            }
        } else {
            out = std::format_to(out, "{}", chiz::to_string(ev.code));
        }

        if (ev.kind == chiz::KeyEventKind::Repeat)  out = std::format_to(out, " [repeat]");
        if (ev.kind == chiz::KeyEventKind::Release) out = std::format_to(out, " [release]");
        return out;
    }
};

template <>
struct std::formatter<chiz::MouseEvent> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

    auto format(const chiz::MouseEvent& ev, std::format_context& ctx) const {
        const auto kind_str = [&]() -> std::string_view {
            switch (ev.kind) {
                case chiz::MouseEventKind::Down:        return "Down";
                case chiz::MouseEventKind::Up:          return "Up";
                case chiz::MouseEventKind::Drag:        return "Drag";
                case chiz::MouseEventKind::Move:        return "Move";
                case chiz::MouseEventKind::ScrollUp:    return "ScrollUp";
                case chiz::MouseEventKind::ScrollDown:  return "ScrollDown";
                case chiz::MouseEventKind::ScrollLeft:  return "ScrollLeft";
                case chiz::MouseEventKind::ScrollRight: return "ScrollRight";
            }
            std::unreachable();
        }();
        const auto btn_str = [&]() -> std::string_view {
            switch (ev.button) {
                case chiz::MouseButton::None:   return "None";
                case chiz::MouseButton::Left:   return "Left";
                case chiz::MouseButton::Middle: return "Middle";
                case chiz::MouseButton::Right:  return "Right";
            }
            std::unreachable();
        }();
        return std::format_to(ctx.out(), "Mouse({} {} @ {})", kind_str, btn_str, ev.position);
    }
};

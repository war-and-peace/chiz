export module chiz:core.style;

import std;
import :core.color;

export namespace chiz {

enum class Modifier : std::uint16_t {
    None           = 0,
    Bold           = 1U << 0U,
    Dim            = 1U << 1U,
    Italic         = 1U << 2U,
    Underline      = 1U << 3U,
    CurlyUnderline = 1U << 4U,
    Blink          = 1U << 5U,
    Reverse        = 1U << 6U,
    Hidden         = 1U << 7U,
    Strikethrough  = 1U << 8U,
};

[[nodiscard]] constexpr Modifier operator|(Modifier lhs, Modifier rhs) noexcept {
    return static_cast<Modifier>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr Modifier operator&(Modifier lhs, Modifier rhs) noexcept {
    return static_cast<Modifier>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

[[nodiscard]] constexpr Modifier operator~(Modifier m) noexcept {
    return static_cast<Modifier>(~std::to_underlying(m));
}

constexpr Modifier& operator|=(Modifier& lhs, Modifier rhs) noexcept {
    lhs = lhs | rhs;
    return lhs;
}

constexpr Modifier& operator&=(Modifier& lhs, Modifier rhs) noexcept {
    lhs = lhs & rhs;
    return lhs;
}

[[nodiscard]] constexpr bool has_modifier(Modifier mask, Modifier flag) noexcept {
    return std::to_underlying(mask & flag) != 0;
}

struct Style {
    Color fg = Color::reset();
    Color bg = Color::reset();
    Color underline_color = Color::reset();
    Modifier add_modifiers = Modifier::None;
    Modifier sub_modifiers = Modifier::None;

    template <typename Self>
    [[nodiscard]] constexpr auto&& with_fg(this Self&& self, Color color) noexcept {
        self.fg = color;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& with_bg(this Self&& self, Color color) noexcept {
        self.bg = color;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& with_underline_color(this Self&& self, Color color) noexcept {
        self.underline_color = color;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& add(this Self&& self, Modifier mod) noexcept {
        self.add_modifiers |= mod;
        self.sub_modifiers &= ~mod;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& remove(this Self&& self, Modifier mod) noexcept {
        self.sub_modifiers |= mod;
        self.add_modifiers &= ~mod;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& bold(this Self&& self) noexcept {
        return std::forward<Self>(self).add(Modifier::Bold);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& dim(this Self&& self) noexcept {
        return std::forward<Self>(self).add(Modifier::Dim);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& italic(this Self&& self) noexcept {
        return std::forward<Self>(self).add(Modifier::Italic);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& underline(this Self&& self) noexcept {
        return std::forward<Self>(self).add(Modifier::Underline);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& curly_underline(this Self&& self) noexcept {
        return std::forward<Self>(self).add(Modifier::CurlyUnderline);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& reverse(this Self&& self) noexcept {
        return std::forward<Self>(self).add(Modifier::Reverse);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& strikethrough(this Self&& self) noexcept {
        return std::forward<Self>(self).add(Modifier::Strikethrough);
    }

    [[nodiscard]] constexpr bool has(Modifier flag) const noexcept {
        return has_modifier(add_modifiers, flag);
    }

    /// Overlay `other` on top of `*this`, overriding only specified fields.
    [[nodiscard]] constexpr Style patch(const Style& other) const noexcept {
        Style out = *this;
        if (!other.fg.is_default()) out.fg = other.fg;
        if (!other.bg.is_default()) out.bg = other.bg;
        if (!other.underline_color.is_default()) out.underline_color = other.underline_color;

        out.add_modifiers = (out.add_modifiers & ~other.sub_modifiers) | other.add_modifiers;
        out.sub_modifiers = (out.sub_modifiers & ~other.add_modifiers) | other.sub_modifiers;
        return out;
    }

    [[nodiscard]] constexpr Style operator|(const Style& other) const noexcept {
        return patch(other);
    }

    [[nodiscard]] constexpr bool operator==(const Style&) const noexcept = default;
};

/// Mixin using C++23 deducing `this` so any widget gains fluent styling without CRTP.
struct StyledMixin {
    Style style{};

    template <typename Self>
    [[nodiscard]] constexpr auto&& fg(this Self&& self, Color color) noexcept {
        self.style.fg = color;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& bg(this Self&& self, Color color) noexcept {
        self.style.bg = color;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& with_style(this Self&& self, Style s) noexcept {
        self.style = self.style.patch(s);
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& bold(this Self&& self) noexcept {
        self.style.add_modifiers |= Modifier::Bold;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& italic(this Self&& self) noexcept {
        self.style.add_modifiers |= Modifier::Italic;
        return std::forward<Self>(self);
    }
};

} // namespace chiz

template <>
struct std::formatter<chiz::Style> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

    auto format(const chiz::Style& s, std::format_context& ctx) const {
        return std::format_to(
            ctx.out(),
            "Style(fg={}, bg={}, mod=0x{:03x})",
            s.fg,
            s.bg,
            std::to_underlying(s.add_modifiers)
        );
    }
};

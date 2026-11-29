export module chiz:widgets.block;

import std;
import :core.geometry;
import :core.style;
import :text;
import :buffer;
import :widgets.base;

export namespace chiz {

enum class BorderSet : std::uint8_t {
    None,
    Plain,
    Rounded,
    Double,
    Thick,
};

enum class Borders : std::uint8_t {
    None   = 0,
    Top    = 1U << 0U,
    Right  = 1U << 1U,
    Bottom = 1U << 2U,
    Left   = 1U << 3U,
    All    = Top | Right | Bottom | Left,
};

[[nodiscard]] constexpr Borders operator|(Borders lhs, Borders rhs) noexcept {
    return static_cast<Borders>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr Borders operator&(Borders lhs, Borders rhs) noexcept {
    return static_cast<Borders>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

[[nodiscard]] constexpr bool has_border(Borders mask, Borders side) noexcept {
    return std::to_underlying(mask & side) != 0;
}

/// Framed container widget with Unicode borders, aligned title, padding, and an optional child.
class Block : public StyledMixin {
public:
    Block() = default;

    template <typename Self>
    [[nodiscard]] auto&& title(
        this Self&& self,
        std::string_view text,
        Alignment align = Alignment::Left
    ) {
        self.title_ = std::string{text};
        self.title_align_ = align;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& title_style(this Self&& self, Style s) noexcept {
        self.title_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& borders(this Self&& self, Borders b) noexcept {
        self.borders_ = b;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& border_set(this Self&& self, BorderSet set) noexcept {
        self.border_set_ = set;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& border_style(this Self&& self, Style s) noexcept {
        self.border_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& padding(this Self&& self, Padding pad) noexcept {
        self.padding_ = pad;
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    [[nodiscard]] auto&& child(this Self&& self, W&& widget) {
        self.child_ = AnyWidget{std::forward<W>(widget)};
        return std::forward<Self>(self);
    }

    [[nodiscard]] Rect inner_area(Rect area) const noexcept;
    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    std::string title_{};
    Alignment title_align_ = Alignment::Left;
    std::optional<Style> title_style_{};
    Borders borders_ = Borders::All;
    BorderSet border_set_ = BorderSet::Rounded;
    std::optional<Style> border_style_{};
    Padding padding_{};
    AnyWidget child_{};
};

static_assert(MeasurableWidget<Block>);

} // namespace chiz

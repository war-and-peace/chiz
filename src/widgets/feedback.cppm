export module chiz:widgets.feedback;

import std;
import :core.geometry;
import :core.style;
import :text;
import :buffer;
import :layout.constraint;
import :layout.flex;
import :widgets.base;
import :widgets.block;
import :widgets.controls;
import :app.focus;

export namespace chiz {

enum class SpinnerStyle : std::uint8_t {
    BrailleDots,
    Line,
    Arc,
    BoxBounce,
};

/// Animated activity spinner driven deterministically by a frame index (ideal for MVU ticks).
class Spinner : public StyledMixin {
public:
    Spinner() = default;

    template <typename Self>
    constexpr auto&& preset(this Self&& self, SpinnerStyle s) noexcept {
        self.preset_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& frame(this Self&& self, std::size_t idx) noexcept {
        self.frame_ = idx;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& label(this Self&& self, std::string_view text) {
        self.label_ = std::string{text};
        return std::forward<Self>(self);
    }

    [[nodiscard]] std::string_view current_glyph() const noexcept;
    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    SpinnerStyle preset_ = SpinnerStyle::BrailleDots;
    std::size_t frame_ = 0;
    std::string label_{};
};

static_assert(MeasurableWidget<Spinner>);

enum class ToastLevel : std::uint8_t {
    Info,
    Success,
    Warning,
    Error,
};

struct ToastItem {
    std::string message{};
    ToastLevel level = ToastLevel::Info;
};

/// Overlay stack of corner-anchored toast notification banners.
class ToastStack : public StyledMixin {
public:
    explicit ToastStack(std::span<const ToastItem> items) noexcept : items_{items} {}

    template <typename Self>
    constexpr auto&& anchor(
        this Self&& self,
        Alignment horizontal,
        Align vertical
    ) noexcept {
        self.horizontal_ = horizontal;
        self.vertical_ = vertical;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& max_width(this Self&& self, std::uint16_t width) noexcept {
        self.max_width_ = width;
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    std::span<const ToastItem> items_{};
    Alignment horizontal_ = Alignment::Right;
    Align vertical_ = Align::Start;
    std::uint16_t max_width_ = 42;
};

static_assert(Widget<ToastStack>);

/// Scrollable viewport wrapper that renders any child widget into an off-screen surface
/// and blits the scrolled window with an optional vertical Scrollbar.
class ScrollView : public StyledMixin {
public:
    ScrollView() = default;

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    auto&& child(this Self&& self, W&& widget) {
        self.child_ = AnyWidget{std::forward<W>(widget)};
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& scroll_y(this Self&& self, std::uint16_t offset) noexcept {
        self.scroll_y_ = offset;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& scroll_x(this Self&& self, std::uint16_t offset) noexcept {
        self.scroll_x_ = offset;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& content_height(this Self&& self, std::uint16_t h) noexcept {
        self.explicit_height_ = h;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& show_scrollbar(this Self&& self, bool show) noexcept {
        self.show_scrollbar_ = show;
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    WidgetId id_{};
    AnyWidget child_{};
    std::uint16_t scroll_y_ = 0;
    std::uint16_t scroll_x_ = 0;
    std::optional<std::uint16_t> explicit_height_{};
    bool show_scrollbar_ = true;
};

static_assert(Widget<ScrollView>);

} // namespace chiz

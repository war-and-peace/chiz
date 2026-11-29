export module chiz:widgets.controls;

import std;
import :core.geometry;
import :core.style;
import :text;
import :buffer;
import :layout.constraint;
import :layout.flex;
import :widgets.base;
import :widgets.block;
import :app.focus;

export namespace chiz {

/// Clickable / focusable button widget recording its screen bounds in the active HitMap.
class Button : public StyledMixin {
public:
    Button() = default;
    explicit Button(std::string_view label) : label_{label} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& label(this Self&& self, std::string_view text) {
        self.label_ = std::string{text};
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& focused(this Self&& self, bool value) noexcept {
        self.focused_ = value;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& focused_style(this Self&& self, Style s) noexcept {
        self.focused_style_ = s;
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    WidgetId id_{};
    std::string label_{};
    bool focused_ = false;
    std::optional<Style> focused_style_{};
};

static_assert(MeasurableWidget<Button>);

/// Interactive checkbox widget (`[✓] Label` / `[ ] Label`).
class Checkbox : public StyledMixin {
public:
    Checkbox() = default;
    explicit Checkbox(std::string_view label, bool checked = false)
        : label_{label}, checked_{checked} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& checked(this Self&& self, bool value) noexcept {
        self.checked_ = value;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& focused(this Self&& self, bool value) noexcept {
        self.focused_ = value;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& focused_style(this Self&& self, Style s) noexcept {
        self.focused_style_ = s;
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    WidgetId id_{};
    std::string label_{};
    bool checked_ = false;
    bool focused_ = false;
    std::optional<Style> focused_style_{};
};

static_assert(MeasurableWidget<Checkbox>);

/// Horizontal tab bar recording per-tab hit boxes as `id.child(index)`.
class Tabs : public StyledMixin {
public:
    Tabs() = default;
    explicit Tabs(std::vector<std::string> titles) : titles_{std::move(titles)} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& titles(this Self&& self, std::vector<std::string> list) {
        self.titles_ = std::move(list);
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& selected(this Self&& self, std::size_t idx) noexcept {
        self.selected_ = idx;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& active_style(this Self&& self, Style s) noexcept {
        self.active_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& divider(this Self&& self, std::string_view sep) {
        self.divider_ = std::string{sep};
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    WidgetId id_{};
    std::vector<std::string> titles_{};
    std::size_t selected_ = 0;
    std::optional<Style> active_style_{};
    std::string divider_{" │ "};
};

static_assert(MeasurableWidget<Tabs>);

/// Proportional scrollbar indicator for lists, tables, and scrollable paragraphs.
class Scrollbar : public StyledMixin {
public:
    explicit Scrollbar(Direction dir = Direction::Vertical) noexcept : direction_{dir} {}

    template <typename Self>
    constexpr auto&& content_length(this Self&& self, std::size_t total) noexcept {
        self.content_len_ = total;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& viewport_length(this Self&& self, std::size_t visible) noexcept {
        self.viewport_len_ = visible;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& offset(this Self&& self, std::size_t pos) noexcept {
        self.offset_ = pos;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& thumb_style(this Self&& self, Style s) noexcept {
        self.thumb_style_ = s;
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const noexcept;
    void render(Viewport& vp) const;

private:
    Direction direction_ = Direction::Vertical;
    std::size_t content_len_ = 0;
    std::size_t viewport_len_ = 0;
    std::size_t offset_ = 0;
    std::optional<Style> thumb_style_{};
};

static_assert(MeasurableWidget<Scrollbar>);

/// Resizable two-pane splitter separated by a 1-cell divider that records `id` for mouse dragging.
class SplitPane : public StyledMixin {
public:
    explicit SplitPane(Direction dir = Direction::Horizontal) noexcept : direction_{dir} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& ratio(this Self&& self, double r) noexcept {
        self.ratio_ = std::clamp(r, 0.1, 0.9);
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& divider_style(this Self&& self, Style s) noexcept {
        self.divider_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    auto&& first(this Self&& self, W&& widget) {
        self.first_ = AnyWidget{std::forward<W>(widget)};
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    auto&& second(this Self&& self, W&& widget) {
        self.second_ = AnyWidget{std::forward<W>(widget)};
        return std::forward<Self>(self);
    }

    /// Computes a clamped split ratio [0.1, 0.9] from a mouse drag position inside the SplitPane bounds.
    [[nodiscard]] static double ratio_from_point(
        Direction dir,
        Rect bounds,
        Point point
    ) noexcept;

    void render(Viewport& vp) const;

private:
    Direction direction_ = Direction::Horizontal;
    WidgetId id_{};
    double ratio_ = 0.5;
    std::optional<Style> divider_style_{};
    AnyWidget first_{};
    AnyWidget second_{};
};

static_assert(Widget<SplitPane>);

/// Convenience centered modal dialog overlay recording `id` over its bounding box.
class Modal : public StyledMixin {
public:
    Modal() = default;

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& title(this Self&& self, std::string_view text) {
        self.title_ = std::string{text};
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& size(this Self&& self, Size sz) noexcept {
        self.size_ = sz;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& border_style(this Self&& self, Style s) noexcept {
        self.border_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self, Widget W>
    auto&& child(this Self&& self, W&& widget) {
        self.child_ = AnyWidget{std::forward<W>(widget)};
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    WidgetId id_{};
    std::string title_{};
    Size size_{40, 10};
    std::optional<Style> border_style_{};
    AnyWidget child_{};
};

static_assert(Widget<Modal>);

} // namespace chiz

export module chiz:widgets.primitives;

import std;
import :core.geometry;
import :core.style;
import :text;
import :buffer;
import :layout.constraint;
import :widgets.base;
import :widgets.block;

export namespace chiz {

/// Horizontal or vertical divider line with optional aligned label.
class Rule : public StyledMixin {
public:
    explicit Rule(Direction dir = Direction::Horizontal) noexcept : direction_{dir} {}

    [[nodiscard]] static Rule horizontal(std::string_view title = {}) {
        Rule r{Direction::Horizontal};
        if (!title.empty()) {
            r.label_ = std::string{title};
        }
        return r;
    }

    [[nodiscard]] static Rule vertical() noexcept {
        return Rule{Direction::Vertical};
    }

    template <typename Self>
    [[nodiscard]] auto&& label(
        this Self&& self,
        std::string_view text,
        Alignment align = Alignment::Center
    ) {
        self.label_ = std::string{text};
        self.align_ = align;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& border_set(this Self&& self, BorderSet set) noexcept {
        self.border_set_ = set;
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const noexcept;
    void render(Viewport& vp) const;

private:
    Direction direction_ = Direction::Horizontal;
    std::string label_{};
    Alignment align_ = Alignment::Center;
    BorderSet border_set_ = BorderSet::Plain;
};

static_assert(MeasurableWidget<Rule>);

/// Smooth progress bar using Unicode 1/8th horizontal block characters for sub-cell precision.
class Gauge : public StyledMixin {
public:
    Gauge() = default;

    template <typename Self>
    [[nodiscard]] constexpr auto&& ratio(this Self&& self, double value) noexcept {
        self.ratio_ = std::clamp(value, 0.0, 1.0);
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& percent(this Self&& self, std::uint8_t pct) noexcept {
        self.ratio_ = static_cast<double>(std::min<std::uint8_t>(pct, 100)) / 100.0;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& label(this Self&& self, std::string_view text) {
        self.label_ = std::string{text};
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& show_percent(this Self&& self, bool show) noexcept {
        self.show_percent_ = show;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& bar_style(this Self&& self, Style s) noexcept {
        self.bar_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& track_style(this Self&& self, Style s) noexcept {
        self.track_style_ = s;
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const noexcept;
    void render(Viewport& vp) const;

private:
    double ratio_ = 0.0;
    std::string label_{};
    bool show_percent_ = true;
    std::optional<Style> bar_style_{};
    std::optional<Style> track_style_{};
};

static_assert(MeasurableWidget<Gauge>);

/// Clickable OSC 8 terminal hyperlink widget (renders underlined label linked to `url`).
class Hyperlink : public StyledMixin {
public:
    Hyperlink(std::string_view label, std::string_view url)
        : label_{label}, url_{url} {}

    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    std::string label_{};
    std::string url_{};
};

static_assert(MeasurableWidget<Hyperlink>);

} // namespace chiz

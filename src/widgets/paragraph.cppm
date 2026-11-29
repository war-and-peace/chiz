export module chiz:widgets.paragraph;

import std;
import :core.geometry;
import :core.style;
import :text;
import :buffer;
import :widgets.base;

export namespace chiz {

/// Styled multi-line text widget supporting word wrapping, alignment, scrolling, and intrinsic sizing.
class Paragraph : public StyledMixin {
public:
    Paragraph() = default;

    explicit Paragraph(Text text) : text_{std::move(text)} {}
    explicit Paragraph(Line line) : text_{Text{{std::move(line)}}} {}
    explicit Paragraph(std::string_view str) : text_{Text::from_string(str)} {}

    template <typename Self>
    [[nodiscard]] constexpr auto&& wrap(this Self&& self, bool enabled) noexcept {
        self.wrap_ = enabled;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& align(this Self&& self, Alignment a) noexcept {
        self.alignment_ = a;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& scroll(this Self&& self, std::uint16_t offset_y) noexcept {
        self.scroll_y_ = offset_y;
        return std::forward<Self>(self);
    }

    [[nodiscard]] Size measure(Size available) const;
    void render(Viewport& vp) const;

private:
    Text text_{};
    bool wrap_ = true;
    std::optional<Alignment> alignment_{};
    std::uint16_t scroll_y_ = 0;
};

static_assert(MeasurableWidget<Paragraph>);

} // namespace chiz

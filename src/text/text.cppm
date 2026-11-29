export module chiz:text;

import std;
import :core.style;
import :text.grapheme;

export namespace chiz {

enum class Alignment : std::uint8_t {
    Left,
    Center,
    Right,
};

struct Span : StyledMixin {
    std::string content{};

    constexpr Span() = default;

    explicit Span(std::string text, Style s = {})
        : StyledMixin{s}, content{std::move(text)} {}

    explicit Span(std::string_view text, Style s = {})
        : StyledMixin{s}, content{text} {}

    [[nodiscard]] static Span raw(std::string_view text) {
        return Span{text};
    }

    [[nodiscard]] static Span styled(std::string_view text, Style s) {
        return Span{text, s};
    }

    [[nodiscard]] std::size_t display_width() const {
        return chiz::display_width(content);
    }

    [[nodiscard]] bool empty() const noexcept {
        return content.empty();
    }

    [[nodiscard]] bool operator==(const Span&) const = default;
};

struct Line {
    std::vector<Span> spans{};
    Alignment alignment = Alignment::Left;

    Line() = default;

    explicit Line(std::vector<Span> s, Alignment align = Alignment::Left)
        : spans{std::move(s)}, alignment{align} {}

    explicit Line(std::string_view text, Style style = {}, Alignment align = Alignment::Left)
        : spans{Span{text, style}}, alignment{align} {}

    template <typename Self>
    [[nodiscard]] auto&& aligned(this Self&& self, Alignment align) noexcept {
        self.alignment = align;
        return std::forward<Self>(self);
    }

    void push_span(Span span) {
        if (!span.empty()) {
            spans.push_back(std::move(span));
        }
    }

    [[nodiscard]] std::size_t display_width() const {
        std::size_t total = 0;
        for (const auto& span : spans) {
            total += span.display_width();
        }
        return total;
    }

    [[nodiscard]] bool empty() const noexcept {
        return std::ranges::all_of(spans, [](const Span& s) { return s.empty(); });
    }

    [[nodiscard]] bool operator==(const Line&) const = default;
};

struct Text {
    std::vector<Line> lines{};

    Text() = default;

    explicit Text(std::vector<Line> l) : lines{std::move(l)} {}

    [[nodiscard]] static Text from_string(
        std::string_view str,
        Style style = {},
        Alignment align = Alignment::Left
    );

    [[nodiscard]] std::size_t height() const noexcept {
        return lines.size();
    }

    [[nodiscard]] std::size_t width() const {
        std::size_t max_w = 0;
        for (const auto& line : lines) {
            max_w = std::max(max_w, line.display_width());
        }
        return max_w;
    }

    [[nodiscard]] bool empty() const noexcept {
        return lines.empty();
    }

    [[nodiscard]] bool operator==(const Text&) const = default;
};

/// Wraps a styled Line into lines whose display width does not exceed `max_width`.
/// Preserves per-span styles across line breaks and hard-breaks words wider than `max_width`.
[[nodiscard]] std::vector<Line> wrap_line(const Line& line, std::uint16_t max_width);

} // namespace chiz

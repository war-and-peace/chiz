export module chiz:text.grapheme;

import std;

export namespace chiz {

/// A single Unicode Extended Grapheme Cluster (UAX #29) and its terminal cell width (0, 1, or 2).
struct Grapheme {
    std::string_view bytes{};
    std::uint8_t width = 0;

    [[nodiscard]] constexpr bool operator==(const Grapheme&) const noexcept = default;
};

/// Lazily yields Extended Grapheme Clusters from a UTF-8 string using C++23 std::generator.
[[nodiscard]] std::generator<Grapheme> graphemes(std::string_view utf8);

/// Computes the total terminal column width of a UTF-8 string.
[[nodiscard]] std::size_t display_width(std::string_view utf8);

/// Returns the longest UTF-8 prefix of whole grapheme clusters whose display width <= max_width.
[[nodiscard]] std::string_view truncate_to_width(
    std::string_view utf8,
    std::size_t max_width
);

} // namespace chiz

export module chiz:terminal.osc;

import std;
import :core.error;
import :core.color;
import :terminal.backend;

export namespace chiz {

enum class ThemePolarity : std::uint8_t {
    Dark,
    Light,
};

struct TerminalColors {
    std::optional<Color> foreground{};
    std::optional<Color> background{};

    [[nodiscard]] constexpr bool operator==(const TerminalColors&) const noexcept = default;
};

/// Encodes arbitrary bytes into standard RFC 4648 Base64 (used by OSC 52 clipboard).
[[nodiscard]] std::string base64_encode(std::string_view input);

/// Builds an OSC 52 clipboard write escape sequence: `\x1b]52;<selection>;<base64>\x1b\\`.
[[nodiscard]] std::string format_osc52_clipboard(
    std::string_view text,
    char selection = 'c'
);

/// Builds an OSC 8 hyperlink opener: `\x1b]8;[id=<id>];<url>\x1b\\`.
[[nodiscard]] std::string format_osc8_open(
    std::string_view url,
    std::string_view id = {}
);

/// Returns the OSC 8 hyperlink closer: `\x1b]8;;\x1b\\`.
[[nodiscard]] constexpr std::string_view format_osc8_close() noexcept {
    return "\x1b]8;;\x1b\\";
}

/// Builds an OSC 10 (foreground) or OSC 11 (background) color query: `\x1b]<code>;?\x1b\\`.
[[nodiscard]] std::string format_osc_color_query(std::uint8_t osc_code);

/// Returns the ANSI Device Status Report Cursor Position query (`\x1b[6n`).
[[nodiscard]] constexpr std::string_view format_dsr_cursor_query() noexcept {
    return "\x1b[6n";
}

/// Parses an XParseColor spec (`rgb:RRRR/GGGG/BBBB`, `rgb:RR/GG/BB`, `rgb:R/G/B`, `#RRGGBB`).
[[nodiscard]] std::optional<Color> parse_osc_rgb_spec(std::string_view spec) noexcept;

/// Computes WCAG 2.1 perceptual relative luminance in [0.0, 1.0] for an RGB color.
[[nodiscard]] double relative_luminance(Color c) noexcept;

/// Classifies a background color as Dark or Light based on relative luminance.
[[nodiscard]] ThemePolarity detect_polarity(Color bg) noexcept;

/// Copies UTF-8 text to the user's system clipboard via OSC 52 on any TerminalBackend.
template <TerminalBackend B>
[[nodiscard]] Result<void> copy_to_clipboard(
    B& backend,
    std::string_view text,
    char selection = 'c'
) {
    return backend.write_all(format_osc52_clipboard(text, selection));
}

} // namespace chiz

export module chiz:terminal.osc;

import std;
import :core.error;
import :terminal.backend;

export namespace chiz {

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

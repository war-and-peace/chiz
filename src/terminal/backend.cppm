export module chiz:terminal.backend;

import std;
import :core.error;
import :core.geometry;

export namespace chiz {

enum class ColorSupport : std::uint8_t {
    None = 0,
    Ansi16 = 1,
    Ansi256 = 2,
    TrueColor = 3,
};

struct Capabilities {
    ColorSupport colors = ColorSupport::TrueColor;
    bool synchronized_output = true;  // DECSET 2026
    bool hyperlinks = true;           // OSC 8
    bool kitty_keyboard = false;      // CSI > 1 u

    [[nodiscard]] constexpr bool operator==(const Capabilities&) const noexcept = default;
};

/// Compile-time contract satisfied by both real terminal backends (LinuxBackend)
/// and deterministic in-memory test backends (MemoryBackend).
template <typename B>
concept TerminalBackend = requires(B& backend, const B& cbackend, std::string_view bytes) {
    { cbackend.size() } -> std::same_as<Size>;
    { cbackend.capabilities() } -> std::same_as<Capabilities>;
    { backend.write_all(bytes) } -> std::same_as<Result<void>>;
};

} // namespace chiz

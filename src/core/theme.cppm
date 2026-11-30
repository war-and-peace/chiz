export module chiz:core.theme;

import std;
import :core.color;
import :core.style;
import :terminal.backend;
import :terminal.osc;

export namespace chiz {

enum class ThemeToken : std::uint8_t {
    Background,
    Surface,
    Overlay,
    Border,
    BorderFocused,
    Text,
    TextMuted,
    Accent,
    Success,
    Warning,
    Danger,
    Selection,
};

/// Adaptive color & style theme backed by C++23 `std::flat_map` for cache-friendly lookup.
class Theme {
public:
    Theme() = default;

    explicit Theme(std::string name, std::flat_map<ThemeToken, Style> tokens)
        : name_{std::move(name)}, tokens_{std::move(tokens)} {}

    [[nodiscard]] std::string_view name() const noexcept { return name_; }

    template <typename Self>
    auto&& set(this Self&& self, ThemeToken token, Style style) {
        self.tokens_.insert_or_assign(token, style);
        return std::forward<Self>(self);
    }

    [[nodiscard]] Style style(ThemeToken token) const noexcept {
        if (const auto it = tokens_.find(token); it != tokens_.end()) {
            return it->second;
        }
        return Style{};
    }

    [[nodiscard]] Color fg(ThemeToken token) const noexcept {
        return style(token).fg;
    }

    [[nodiscard]] Color bg(ThemeToken token) const noexcept {
        return style(token).bg;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return tokens_.size();
    }

    /// Returns a copy of this theme with every Color downgraded to match `support`.
    [[nodiscard]] Theme downgraded(ColorSupport support) const;

    // Built-in curated theme presets
    [[nodiscard]] static Theme catppuccin_mocha();
    [[nodiscard]] static Theme catppuccin_latte();
    [[nodiscard]] static Theme nord();
    [[nodiscard]] static Theme high_contrast();

    /// Auto-selects dark (Catppuccin Mocha) or light (Catppuccin Latte) from queried
    /// terminal colors and downgrades tokens to match `support`.
    [[nodiscard]] static Theme adaptive(
        const TerminalColors& colors,
        ColorSupport support = ColorSupport::TrueColor
    );

private:
    std::string name_{"default"};
    std::flat_map<ThemeToken, Style> tokens_{};
};

} // namespace chiz

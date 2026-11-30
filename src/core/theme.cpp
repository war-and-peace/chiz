module chiz;

import std;

namespace chiz {

using namespace literals;

namespace {

[[nodiscard]] constexpr Color downgrade_color(Color c, ColorSupport support) noexcept {
    if (c.is_default()) {
        return c;
    }
    switch (support) {
        case ColorSupport::TrueColor:
            return c;
        case ColorSupport::Ansi256:
            return (c.kind == Color::Kind::Rgb24) ? Color::indexed(c.to_ansi256()) : c;
        case ColorSupport::Ansi16:
            return Color::ansi(c.to_ansi16());
        case ColorSupport::None:
            return Color::reset();
    }
    std::unreachable();
}

[[nodiscard]] constexpr Style downgrade_style(Style s, ColorSupport support) noexcept {
    s.fg = downgrade_color(s.fg, support);
    s.bg = downgrade_color(s.bg, support);
    s.underline_color = downgrade_color(s.underline_color, support);
    return s;
}

} // namespace

Theme Theme::downgraded(ColorSupport support) const {
    std::flat_map<ThemeToken, Style> mapped;
    for (const auto& [tok, st] : tokens_) {
        mapped.emplace(tok, downgrade_style(st, support));
    }
    return Theme{name_, std::move(mapped)};
}

Theme Theme::catppuccin_mocha() {
    Theme t{"catppuccin-mocha", {}};
    t.set(ThemeToken::Background,    Style{}.with_bg("#1e1e2e"_rgb).with_fg("#cdd6f4"_rgb))
     .set(ThemeToken::Surface,       Style{}.with_bg("#313244"_rgb).with_fg("#cdd6f4"_rgb))
     .set(ThemeToken::Overlay,       Style{}.with_bg("#45475a"_rgb).with_fg("#cdd6f4"_rgb))
     .set(ThemeToken::Border,        Style{}.with_fg("#585b70"_rgb))
     .set(ThemeToken::BorderFocused, Style{}.with_fg("#89b4fa"_rgb).bold())
     .set(ThemeToken::Text,          Style{}.with_fg("#cdd6f4"_rgb))
     .set(ThemeToken::TextMuted,     Style{}.with_fg("#a6adc8"_rgb))
     .set(ThemeToken::Accent,        Style{}.with_fg("#89b4fa"_rgb).bold())
     .set(ThemeToken::Success,       Style{}.with_fg("#a6e3a1"_rgb))
     .set(ThemeToken::Warning,       Style{}.with_fg("#f9e2af"_rgb))
     .set(ThemeToken::Danger,        Style{}.with_fg("#f38ba8"_rgb).bold())
     .set(ThemeToken::Selection,     Style{}.with_bg("#89b4fa"_rgb).with_fg("#1e1e2e"_rgb).bold());
    return t;
}

Theme Theme::catppuccin_latte() {
    Theme t{"catppuccin-latte", {}};
    t.set(ThemeToken::Background,    Style{}.with_bg("#eff1f5"_rgb).with_fg("#4c4f69"_rgb))
     .set(ThemeToken::Surface,       Style{}.with_bg("#e6e9ef"_rgb).with_fg("#4c4f69"_rgb))
     .set(ThemeToken::Overlay,       Style{}.with_bg("#ccd0da"_rgb).with_fg("#4c4f69"_rgb))
     .set(ThemeToken::Border,        Style{}.with_fg("#9ca0b0"_rgb))
     .set(ThemeToken::BorderFocused, Style{}.with_fg("#1e66f5"_rgb).bold())
     .set(ThemeToken::Text,          Style{}.with_fg("#4c4f69"_rgb))
     .set(ThemeToken::TextMuted,     Style{}.with_fg("#6c6f85"_rgb))
     .set(ThemeToken::Accent,        Style{}.with_fg("#1e66f5"_rgb).bold())
     .set(ThemeToken::Success,       Style{}.with_fg("#40a02b"_rgb))
     .set(ThemeToken::Warning,       Style{}.with_fg("#df8e1d"_rgb))
     .set(ThemeToken::Danger,        Style{}.with_fg("#d20f39"_rgb).bold())
     .set(ThemeToken::Selection,     Style{}.with_bg("#1e66f5"_rgb).with_fg("#eff1f5"_rgb).bold());
    return t;
}

Theme Theme::nord() {
    Theme t{"nord", {}};
    t.set(ThemeToken::Background,    Style{}.with_bg("#2e3440"_rgb).with_fg("#eceff4"_rgb))
     .set(ThemeToken::Surface,       Style{}.with_bg("#3b4252"_rgb).with_fg("#eceff4"_rgb))
     .set(ThemeToken::Overlay,       Style{}.with_bg("#434c5e"_rgb).with_fg("#eceff4"_rgb))
     .set(ThemeToken::Border,        Style{}.with_fg("#4c566a"_rgb))
     .set(ThemeToken::BorderFocused, Style{}.with_fg("#88c0d0"_rgb).bold())
     .set(ThemeToken::Text,          Style{}.with_fg("#eceff4"_rgb))
     .set(ThemeToken::TextMuted,     Style{}.with_fg("#d8dee9"_rgb))
     .set(ThemeToken::Accent,        Style{}.with_fg("#88c0d0"_rgb).bold())
     .set(ThemeToken::Success,       Style{}.with_fg("#a3be8c"_rgb))
     .set(ThemeToken::Warning,       Style{}.with_fg("#ebcb8b"_rgb))
     .set(ThemeToken::Danger,        Style{}.with_fg("#bf616a"_rgb).bold())
     .set(ThemeToken::Selection,     Style{}.with_bg("#88c0d0"_rgb).with_fg("#2e3440"_rgb).bold());
    return t;
}

Theme Theme::high_contrast() {
    Theme t{"high-contrast", {}};
    t.set(ThemeToken::Background,    Style{}.with_bg(Color::black()).with_fg(Color::bright_white()))
     .set(ThemeToken::Surface,       Style{}.with_bg(Color::black()).with_fg(Color::bright_white()))
     .set(ThemeToken::Overlay,       Style{}.with_bg(Color::blue()).with_fg(Color::bright_white()))
     .set(ThemeToken::Border,        Style{}.with_fg(Color::white()))
     .set(ThemeToken::BorderFocused, Style{}.with_fg(Color::bright_yellow()).bold())
     .set(ThemeToken::Text,          Style{}.with_fg(Color::bright_white()))
     .set(ThemeToken::TextMuted,     Style{}.with_fg(Color::white()))
     .set(ThemeToken::Accent,        Style{}.with_fg(Color::bright_cyan()).bold())
     .set(ThemeToken::Success,       Style{}.with_fg(Color::bright_green()).bold())
     .set(ThemeToken::Warning,       Style{}.with_fg(Color::bright_yellow()).bold())
     .set(ThemeToken::Danger,        Style{}.with_fg(Color::bright_red()).bold())
     .set(ThemeToken::Selection,     Style{}.with_bg(Color::bright_yellow()).with_fg(Color::black()).bold());
    return t;
}

Theme Theme::adaptive(const TerminalColors& colors, ColorSupport support) {
    ThemePolarity polarity = ThemePolarity::Dark;
    if (colors.background.has_value()) {
        polarity = detect_polarity(*colors.background);
    }
    Theme chosen = (polarity == ThemePolarity::Light)
        ? catppuccin_latte()
        : catppuccin_mocha();
    return chosen.downgraded(support);
}

} // namespace chiz

module chiz;

import std;

namespace chiz {

namespace {

constexpr std::array<std::string_view, 9> kEighthBlocks{
    " ", "▏", "▎", "▍", "▌", "▋", "▊", "▉", "█"
};

[[nodiscard]] constexpr std::string_view rule_glyph(Direction dir, BorderSet set) noexcept {
    if (dir == Direction::Horizontal) {
        switch (set) {
            case BorderSet::Double: return "═";
            case BorderSet::Thick:  return "━";
            default:                return "─";
        }
    }
    switch (set) {
        case BorderSet::Double: return "║";
        case BorderSet::Thick:  return "┃";
        default:                return "│";
    }
}

} // namespace

Size Rule::measure(Size available) const noexcept {
    if (direction_ == Direction::Horizontal) {
        return Size{available.width, std::min<std::uint16_t>(1, available.height)};
    }
    return Size{std::min<std::uint16_t>(1, available.width), available.height};
}

void Rule::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    const Size sz = vp.size();
    const std::string_view glyph = rule_glyph(direction_, border_set_);

    if (direction_ == Direction::Vertical) {
        const auto x = static_cast<std::int16_t>(sz.width / 2U);
        for (std::uint16_t y = 0; y < sz.height; ++y) {
            vp.put_cell(x, static_cast<std::int16_t>(y), Grapheme{glyph, 1}, style);
        }
        return;
    }

    const auto y = static_cast<std::int16_t>(sz.height / 2U);
    for (std::uint16_t x = 0; x < sz.width; ++x) {
        vp.put_cell(static_cast<std::int16_t>(x), y, Grapheme{glyph, 1}, style);
    }

    if (!label_.empty() && sz.width >= 4) {
        const std::string padded = std::format(" {} ", label_);
        const std::string_view clipped = truncate_to_width(padded, sz.width - 2U);
        const std::size_t lw = display_width(clipped);

        std::int16_t lx = 1;
        if (align_ == Alignment::Center && lw < sz.width) {
            lx = static_cast<std::int16_t>((sz.width - lw) / 2uz);
        } else if (align_ == Alignment::Right && lw + 1uz < sz.width) {
            lx = static_cast<std::int16_t>(sz.width - lw - 1uz);
        }
        vp.put_text(lx, y, clipped, style);
    }
}

Size Gauge::measure(Size available) const noexcept {
    return Size{available.width, std::min<std::uint16_t>(1, available.height)};
}

void Gauge::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    const Size sz = vp.size();
    const Style filled_s = bar_style_.has_value() ? style.patch(*bar_style_) : style;
    const Style track_s = track_style_.has_value() ? style.patch(*track_style_) : style;

    // Optional right-side label/percentage string
    std::string suffix;
    if (!label_.empty()) {
        suffix = std::format(" {}", label_);
    } else if (show_percent_) {
        const auto pct = static_cast<unsigned>(std::lround(ratio_ * 100.0));
        suffix = std::format(" {:3}%", pct);
    }

    const std::size_t suffix_w = display_width(suffix);
    const bool draw_suffix = !suffix.empty() && sz.width > suffix_w + 2uz;
    const std::uint16_t bar_cols = draw_suffix
        ? static_cast<std::uint16_t>(sz.width - suffix_w)
        : sz.width;

    // 8 sub-cell steps per column for smooth Unicode 1/8th-block rendering
    const auto total_eighths = static_cast<std::uint32_t>(
        std::lround(ratio_ * static_cast<double>(bar_cols) * 8.0)
    );
    const std::uint32_t full_cells = total_eighths / 8U;
    const std::uint32_t rem_eighths = total_eighths % 8U;

    const auto mid_y = static_cast<std::int16_t>(sz.height / 2U);
    for (std::uint16_t x = 0; x < bar_cols; ++x) {
        if (x < full_cells) {
            vp.put_cell(static_cast<std::int16_t>(x), mid_y, Grapheme{kEighthBlocks[8], 1}, filled_s);
        } else if (x == full_cells && rem_eighths > 0U) {
            // Draw fractional block with filled fg on track bg
            Style frac_s = filled_s;
            if (!track_s.bg.is_default()) {
                frac_s.bg = track_s.bg;
            }
            vp.put_cell(
                static_cast<std::int16_t>(x),
                mid_y,
                Grapheme{kEighthBlocks[rem_eighths], 1},
                frac_s
            );
        } else {
            vp.put_cell(static_cast<std::int16_t>(x), mid_y, Grapheme{"░", 1}, track_s);
        }
    }

    if (draw_suffix) {
        vp.put_text(static_cast<std::int16_t>(bar_cols), mid_y, suffix, style);
    }
}

Size Hyperlink::measure(Size available) const {
    return Size{
        static_cast<std::uint16_t>(std::min<std::size_t>(display_width(label_), available.width)),
        std::min<std::uint16_t>(1, available.height)
    };
}

void Hyperlink::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }
    const Style link_style = style.patch(Style{}.underline());
    vp.put_link(0, 0, label_, url_, link_style);
}

} // namespace chiz

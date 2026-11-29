module chiz;

import std;

namespace chiz {

namespace {

struct BorderGlyphs {
    std::string_view top_left;
    std::string_view top_right;
    std::string_view bottom_left;
    std::string_view bottom_right;
    std::string_view horizontal;
    std::string_view vertical;
};

[[nodiscard]] constexpr BorderGlyphs glyphs_for(BorderSet set) noexcept {
    switch (set) {
        case BorderSet::None:
            return {" ", " ", " ", " ", " ", " "};
        case BorderSet::Plain:
            return {"┌", "┐", "└", "┘", "─", "│"};
        case BorderSet::Rounded:
            return {"╭", "╮", "╰", "╯", "─", "│"};
        case BorderSet::Double:
            return {"╔", "╗", "╚", "╝", "═", "║"};
        case BorderSet::Thick:
            return {"┏", "┓", "┗", "┛", "━", "┃"};
    }
    std::unreachable();
}

} // namespace

Rect Block::inner_area(Rect area) const noexcept {
    Padding frame = padding_;
    if (border_set_ != BorderSet::None) {
        if (has_border(borders_, Borders::Top))    frame.top    = static_cast<std::uint16_t>(frame.top + 1);
        if (has_border(borders_, Borders::Bottom)) frame.bottom = static_cast<std::uint16_t>(frame.bottom + 1);
        if (has_border(borders_, Borders::Left))   frame.left   = static_cast<std::uint16_t>(frame.left + 1);
        if (has_border(borders_, Borders::Right))  frame.right  = static_cast<std::uint16_t>(frame.right + 1);
    }
    return area.inset(frame);
}

Size Block::measure(Size available) const {
    const Rect inner = inner_area(Rect::from_size(available));
    const auto chrome_w = static_cast<std::uint16_t>(available.width - inner.width);
    const auto chrome_h = static_cast<std::uint16_t>(available.height - inner.height);

    const Size child_sz = child_.empty() ? Size{0, 0} : child_.measure(inner.size());
    const std::size_t title_w = title_.empty() ? 0uz : (display_width(title_) + 2uz);

    const std::uint32_t w = std::max<std::uint32_t>(
        static_cast<std::uint32_t>(child_sz.width) + chrome_w,
        static_cast<std::uint32_t>(title_w) + 2U
    );
    const std::uint32_t h = static_cast<std::uint32_t>(child_sz.height) + chrome_h;

    return Size{
        static_cast<std::uint16_t>(std::min<std::uint32_t>(w, available.width)),
        static_cast<std::uint16_t>(std::min<std::uint32_t>(h, available.height))
    };
}

void Block::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    if (!style.bg.is_default() || style.add_modifiers != Modifier::None) {
        vp.fill(style);
    }

    const Size sz = vp.size();
    const Style bstyle = border_style_.has_value() ? style.patch(*border_style_) : style;
    const Style tstyle = title_style_.has_value() ? style.patch(*title_style_) : bstyle;

    if (border_set_ != BorderSet::None && borders_ != Borders::None) {
        const auto g = glyphs_for(border_set_);
        const bool top = has_border(borders_, Borders::Top);
        const bool bottom = has_border(borders_, Borders::Bottom);
        const bool left = has_border(borders_, Borders::Left);
        const bool right = has_border(borders_, Borders::Right);

        const auto max_x = static_cast<std::int16_t>(sz.width - 1);
        const auto max_y = static_cast<std::int16_t>(sz.height - 1);

        if (top) {
            for (std::int16_t x = 0; x <= max_x; ++x) {
                vp.put_cell(x, 0, Grapheme{g.horizontal, 1}, bstyle);
            }
        }
        if (bottom && sz.height >= 1) {
            for (std::int16_t x = 0; x <= max_x; ++x) {
                vp.put_cell(x, max_y, Grapheme{g.horizontal, 1}, bstyle);
            }
        }
        if (left) {
            for (std::int16_t y = 0; y <= max_y; ++y) {
                vp.put_cell(0, y, Grapheme{g.vertical, 1}, bstyle);
            }
        }
        if (right && sz.width >= 1) {
            for (std::int16_t y = 0; y <= max_y; ++y) {
                vp.put_cell(max_x, y, Grapheme{g.vertical, 1}, bstyle);
            }
        }

        // Corners
        if (top && left)                      vp.put_cell(0, 0, Grapheme{g.top_left, 1}, bstyle);
        if (top && right && sz.width >= 2)    vp.put_cell(max_x, 0, Grapheme{g.top_right, 1}, bstyle);
        if (bottom && left && sz.height >= 2) vp.put_cell(0, max_y, Grapheme{g.bottom_left, 1}, bstyle);
        if (bottom && right && sz.width >= 2 && sz.height >= 2) {
            vp.put_cell(max_x, max_y, Grapheme{g.bottom_right, 1}, bstyle);
        }

        // Title along the top border
        if (top && !title_.empty() && sz.width >= 4) {
            const std::int16_t avail_start = left ? 2 : 0;
            const std::uint16_t avail_width = static_cast<std::uint16_t>(
                sz.width - static_cast<std::uint16_t>(left ? 2 : 0) - static_cast<std::uint16_t>(right ? 2 : 0)
            );
            if (avail_width > 0) {
                const std::string_view clipped = truncate_to_width(title_, avail_width);
                const std::size_t tw = display_width(clipped);
                std::int16_t tx = avail_start;
                if (title_align_ == Alignment::Center && tw < avail_width) {
                    tx = static_cast<std::int16_t>(avail_start + static_cast<std::int16_t>((avail_width - tw) / 2uz));
                } else if (title_align_ == Alignment::Right && tw < avail_width) {
                    tx = static_cast<std::int16_t>(avail_start + static_cast<std::int16_t>(avail_width - tw));
                }
                vp.put_text(tx, 0, clipped, tstyle);
            }
        }
    }

    if (!child_.empty()) {
        const Rect inner = inner_area(Rect::from_size(sz));
        if (!inner.empty()) {
            Viewport inner_vp = vp.subview(inner);
            child_.render(inner_vp);
        }
    }
}

} // namespace chiz

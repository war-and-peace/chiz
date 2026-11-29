module chiz;

import std;

namespace chiz {

void List::render(Viewport& vp) const {
    if (vp.empty() || state_ == nullptr) {
        return;
    }

    vp.record_hit(id_);
    if (!style.bg.is_default()) {
        vp.fill(style);
    }

    const Size sz = vp.size();
    const bool need_scroll = show_scrollbar_ && items_.size() > sz.height && sz.width >= 3;
    const std::uint16_t content_w = need_scroll
        ? static_cast<std::uint16_t>(sz.width - 1U)
        : sz.width;

    const std::size_t start = state_->visible_offset(items_.size(), sz.height);
    const std::size_t end = std::min(items_.size(), start + sz.height);

    const Style hl_style = highlight_style_.has_value()
        ? style.patch(*highlight_style_)
        : style.patch(Style{}.reverse().bold());

    const std::size_t sym_w = display_width(highlight_symbol_);
    const std::string blank_prefix(sym_w, ' ');

    Viewport content_vp = vp.subview(Rect{0, 0, content_w, sz.height});
    for (std::size_t idx = start; idx < end; ++idx) {
        const auto row_y = static_cast<std::int16_t>(idx - start);
        const bool is_sel = (idx == state_->selected);
        const Style row_style = is_sel ? hl_style : style;

        Viewport row_vp = content_vp.subview(Rect{0, row_y, content_w, 1});
        if (is_sel) {
            row_vp.fill(row_style);
        }
        if (id_.valid()) {
            row_vp.record_hit(id_.child(static_cast<std::uint64_t>(idx)));
        }

        const auto adv = row_vp.put_text(0, 0, is_sel ? highlight_symbol_ : blank_prefix, row_style);
        row_vp.put_text(static_cast<std::int16_t>(adv), 0, items_[idx], row_style);
    }

    if (need_scroll) {
        Viewport sb_vp = vp.subview(Rect{static_cast<std::int16_t>(content_w), 0, 1, sz.height});
        Scrollbar{Direction::Vertical}
            .with_style(style)
            .content_length(items_.size())
            .viewport_length(sz.height)
            .offset(start)
            .render(sb_vp);
    }
}

void Table::render(Viewport& vp) const {
    if (vp.empty() || state_ == nullptr) {
        return;
    }

    vp.record_hit(id_);
    if (!style.bg.is_default()) {
        vp.fill(style);
    }

    const Size sz = vp.size();
    const bool has_header = !headers_.empty() && sz.height >= 2;
    const std::uint16_t header_rows = has_header ? 2 : 0;
    const std::uint16_t data_height = (sz.height > header_rows)
        ? static_cast<std::uint16_t>(sz.height - header_rows)
        : 0;

    const bool need_scroll = show_scrollbar_ && rows_.size() > data_height && sz.width >= 4;
    const std::uint16_t content_w = need_scroll
        ? static_cast<std::uint16_t>(sz.width - 1U)
        : sz.width;

    // Determine column count and build column layout
    std::size_t col_count = widths_.size();
    if (col_count == 0uz) {
        col_count = headers_.size();
        if (col_count == 0uz && !rows_.empty()) {
            col_count = rows_.front().size();
        }
    }
    if (col_count == 0uz) {
        return;
    }

    FlexLayout col_layout = FlexLayout::horizontal().gap(col_gap_);
    for (std::size_t c = 0; c < col_count; ++c) {
        col_layout.add(c < widths_.size() ? widths_[c] : Constraint::fill(1));
    }
    const auto col_rects = col_layout.split(Rect{0, 0, content_w, 1});

    const Style hdr_s = header_style_.has_value()
        ? style.patch(*header_style_)
        : style.patch(Style{}.bold());
    const Style hl_s = highlight_style_.has_value()
        ? style.patch(*highlight_style_)
        : style.patch(Style{}.reverse().bold());

    if (has_header) {
        for (std::size_t c = 0; c < std::min(headers_.size(), col_rects.size()); ++c) {
            if (!col_rects[c].empty()) {
                Viewport cell_vp = vp.subview(col_rects[c]);
                cell_vp.put_text(0, 0, headers_[c], hdr_s);
            }
        }
        // Thin header divider
        for (std::uint16_t x = 0; x < content_w; ++x) {
            vp.put_cell(static_cast<std::int16_t>(x), 1, Grapheme{"─", 1}, style);
        }
    }

    if (data_height == 0) {
        return;
    }

    const std::size_t start = state_->visible_offset(rows_.size(), data_height);
    const std::size_t end = std::min(rows_.size(), start + data_height);

    for (std::size_t r = start; r < end; ++r) {
        const auto row_y = static_cast<std::int16_t>(header_rows + (r - start));
        const bool is_sel = (r == state_->selected);
        const Style row_s = is_sel ? hl_s : style;

        Viewport row_vp = vp.subview(Rect{0, row_y, content_w, 1});
        if (is_sel) {
            row_vp.fill(row_s);
        }
        if (id_.valid()) {
            row_vp.record_hit(id_.child(static_cast<std::uint64_t>(r)));
        }

        const auto& row_cells = rows_[r];
        for (std::size_t c = 0; c < std::min(row_cells.size(), col_rects.size()); ++c) {
            if (!col_rects[c].empty()) {
                Viewport cell_vp = row_vp.subview(Rect{col_rects[c].x, 0, col_rects[c].width, 1});
                cell_vp.put_text(0, 0, row_cells[c], row_s);
            }
        }
    }

    if (need_scroll) {
        Viewport sb_vp = vp.subview(Rect{
            static_cast<std::int16_t>(content_w),
            static_cast<std::int16_t>(header_rows),
            1,
            data_height
        });
        Scrollbar{Direction::Vertical}
            .with_style(style)
            .content_length(rows_.size())
            .viewport_length(data_height)
            .offset(start)
            .render(sb_vp);
    }
}

} // namespace chiz

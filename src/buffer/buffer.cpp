module chiz;

import std;

namespace chiz {

Buffer::Buffer(Size size) {
    resize(size);
}

void Buffer::resize(Size new_size) {
    size_ = new_size;
    cells_.assign(size_.area(), Cell{});
    overflow_arena_.clear();
    link_table_.clear();
}

void Buffer::clear(Style style) {
    overflow_arena_.clear();
    link_table_.clear();
    for (auto& cell : cells_) {
        cell.reset(style);
    }
}

std::uint16_t Buffer::intern_link(std::string_view url) {
    if (url.empty()) {
        return 0;
    }
    for (std::size_t i = 0; i < link_table_.size(); ++i) {
        if (link_table_[i] == url) {
            return static_cast<std::uint16_t>(i + 1uz);
        }
    }
    if (link_table_.size() >= std::numeric_limits<std::uint16_t>::max()) {
        return 0;
    }
    link_table_.emplace_back(url);
    return static_cast<std::uint16_t>(link_table_.size());
}

bool Buffer::cell_equals(
    const Cell& lhs,
    const Buffer& rhs_buf,
    const Cell& rhs
) const noexcept {
    if (lhs.style != rhs.style ||
        lhs.width != rhs.width ||
        lhs.continuation != rhs.continuation) {
        return false;
    }
    if (cell_link(lhs) != rhs_buf.cell_link(rhs)) {
        return false;
    }
    if (lhs.continuation) {
        return true;
    }
    return cell_symbol(lhs) == rhs_buf.cell_symbol(rhs);
}

void Buffer::clear_wide_overlap(std::uint16_t x, std::uint16_t y) noexcept {
    auto g = grid();
    Cell& target = g[y, x];
    if (target.continuation && x > 0) {
        Cell& lead = g[y, static_cast<std::uint16_t>(x - 1)];
        lead.reset(lead.style);
        target.reset(target.style);
    } else if (target.width == 2 && static_cast<std::uint32_t>(x) + 1U < size_.width) {
        Cell& trail = g[y, static_cast<std::uint16_t>(x + 1)];
        trail.reset(trail.style);
        target.reset(target.style);
    }
}

void Buffer::write_cell_symbol(
    Cell& cell,
    std::string_view bytes,
    std::uint8_t w,
    Style style,
    std::uint16_t link_id
) {
    if (bytes.size() <= Cell::kInlineCapacity) {
        cell.set_inline(bytes, w, style, link_id);
    } else {
        const auto idx = static_cast<std::uint32_t>(overflow_arena_.size());
        overflow_arena_.emplace_back(bytes);
        cell.set_overflow(idx, w, style, link_id);
    }
}

void Buffer::set_grapheme(
    std::uint16_t x,
    std::uint16_t y,
    Grapheme g,
    Style style,
    std::uint16_t link_id
) {
    if (x >= size_.width || y >= size_.height || g.width == 0 || g.bytes.empty()) {
        return;
    }

    auto view = grid();

    if (g.width == 2) {
        clear_wide_overlap(x, y);
        if (static_cast<std::uint32_t>(x) + 1U >= size_.width) {
            view[y, x].reset(style);
            return;
        }
        const auto next_x = static_cast<std::uint16_t>(x + 1);
        clear_wide_overlap(next_x, y);
        write_cell_symbol(view[y, x], g.bytes, 2, style, link_id);
        view[y, next_x].set_continuation(style, link_id);
        return;
    }

    clear_wide_overlap(x, y);
    write_cell_symbol(view[y, x], g.bytes, 1, style, link_id);
}

std::string Buffer::to_plain_text() const {
    std::string out;
    out.reserve(static_cast<std::size_t>(size_.area()) + size_.height);
    for (std::uint16_t y = 0; y < size_.height; ++y) {
        if (y > 0) {
            out.push_back('\n');
        }
        for (const auto& cell : row(y)) {
            if (!cell.continuation) {
                out.append(cell_symbol(cell));
            }
        }
    }
    return out;
}

Viewport Viewport::subview(Rect local_rect) const noexcept {
    const auto gx = std::clamp<std::int32_t>(
        area_.left() + static_cast<std::int32_t>(local_rect.x),
        std::numeric_limits<std::int16_t>::min(),
        std::numeric_limits<std::int16_t>::max()
    );
    const auto gy = std::clamp<std::int32_t>(
        area_.top() + static_cast<std::int32_t>(local_rect.y),
        std::numeric_limits<std::int16_t>::min(),
        std::numeric_limits<std::int16_t>::max()
    );
    const Rect global_rect{
        static_cast<std::int16_t>(gx),
        static_cast<std::int16_t>(gy),
        local_rect.width,
        local_rect.height
    };
    return Viewport{*buffer_, area_.intersect(global_rect), hit_map_};
}

void Viewport::fill(Style style) {
    if (empty()) {
        return;
    }
    for (std::uint16_t ly = 0; ly < area_.height; ++ly) {
        const auto gy = static_cast<std::uint16_t>(area_.top() + static_cast<std::int32_t>(ly));
        for (std::uint16_t lx = 0; lx < area_.width; ++lx) {
            const auto gx = static_cast<std::uint16_t>(area_.left() + static_cast<std::int32_t>(lx));
            buffer_->set_grapheme(gx, gy, Grapheme{" ", 1}, style);
        }
    }
}

void Viewport::put_cell(
    std::int16_t lx,
    std::int16_t ly,
    Grapheme g,
    Style style,
    std::uint16_t link_id
) {
    if (empty() || g.width == 0 || g.bytes.empty()) {
        return;
    }
    if (lx < 0 || ly < 0) {
        return;
    }
    const auto ux = static_cast<std::uint16_t>(lx);
    const auto uy = static_cast<std::uint16_t>(ly);
    if (ux >= area_.width || uy >= area_.height) {
        return;
    }

    const auto gx = static_cast<std::uint16_t>(area_.left() + static_cast<std::int32_t>(ux));
    const auto gy = static_cast<std::uint16_t>(area_.top() + static_cast<std::int32_t>(uy));

    if (g.width == 2 && static_cast<std::uint32_t>(ux) + 1U >= area_.width) {
        buffer_->set_grapheme(gx, gy, Grapheme{" ", 1}, style, 0);
        return;
    }

    buffer_->set_grapheme(gx, gy, g, style, link_id);
}

std::uint16_t Viewport::put_text(
    std::int16_t lx,
    std::int16_t ly,
    std::string_view text,
    Style style,
    std::uint16_t link_id
) {
    if (empty() || ly < 0 || static_cast<std::uint16_t>(ly) >= area_.height) {
        return 0;
    }

    std::int32_t col = lx;
    std::uint16_t drawn_cols = 0;

    for (const auto& g : graphemes(text)) {
        if (g.width == 0) {
            continue;
        }
        if (col >= static_cast<std::int32_t>(area_.width)) {
            break;
        }
        if (col + static_cast<std::int32_t>(g.width) <= 0) {
            col += g.width;
            continue;
        }
        if (col < 0) {
            put_cell(0, ly, Grapheme{" ", 1}, style, 0);
            col += g.width;
            drawn_cols = static_cast<std::uint16_t>(drawn_cols + 1);
            continue;
        }
        if (col + static_cast<std::int32_t>(g.width) > static_cast<std::int32_t>(area_.width)) {
            put_cell(static_cast<std::int16_t>(col), ly, Grapheme{" ", 1}, style, 0);
            drawn_cols = static_cast<std::uint16_t>(drawn_cols + 1);
            break;
        }

        put_cell(static_cast<std::int16_t>(col), ly, g, style, link_id);
        col += g.width;
        drawn_cols = static_cast<std::uint16_t>(drawn_cols + g.width);
    }

    return drawn_cols;
}

std::uint16_t Viewport::put_link(
    std::int16_t lx,
    std::int16_t ly,
    std::string_view label,
    std::string_view url,
    Style style
) {
    if (empty()) {
        return 0;
    }
    const std::uint16_t link_id = buffer_->intern_link(url);
    return put_text(lx, ly, label, style, link_id);
}

std::uint16_t Viewport::put_span(std::int16_t lx, std::int16_t ly, const Span& span) {
    return put_text(lx, ly, span.content, span.style);
}

void Viewport::put_line(std::int16_t ly, const Line& line) {
    if (empty() || ly < 0 || static_cast<std::uint16_t>(ly) >= area_.height) {
        return;
    }

    const std::size_t line_w = line.display_width();
    std::int32_t start_x = 0;
    if (line.alignment == Alignment::Center && line_w < area_.width) {
        start_x = static_cast<std::int32_t>((area_.width - line_w) / 2uz);
    } else if (line.alignment == Alignment::Right && line_w < area_.width) {
        start_x = static_cast<std::int32_t>(area_.width - line_w);
    }

    std::int32_t cursor_x = start_x;
    for (const auto& span : line.spans) {
        if (cursor_x >= static_cast<std::int32_t>(area_.width)) {
            break;
        }
        const auto advanced = put_span(static_cast<std::int16_t>(cursor_x), ly, span);
        cursor_x += advanced;
    }
}

} // namespace chiz

module chiz;

import std;

namespace chiz {

namespace {

constexpr std::size_t kMaxUndoHistory = 200uz;

struct AreaCluster {
    std::size_t byte_start;
    std::size_t byte_len;
    std::uint8_t width;
};

[[nodiscard]] std::vector<AreaCluster> scan_line(std::string_view sv) {
    std::vector<AreaCluster> out;
    for (const auto& g : graphemes(sv)) {
        out.push_back(AreaCluster{
            static_cast<std::size_t>(g.bytes.data() - sv.data()),
            g.bytes.size(),
            g.width
        });
    }
    return out;
}

[[nodiscard]] std::size_t byte_offset_for_col(
    std::string_view line,
    std::size_t col
) {
    const auto clusters = scan_line(line);
    if (col >= clusters.size()) {
        return line.size();
    }
    return clusters[col].byte_start;
}

} // namespace

void TextAreaState::push_undo() {
    if (undo_stack_.size() >= kMaxUndoHistory) {
        undo_stack_.erase(undo_stack_.begin());
    }
    undo_stack_.push_back(Snapshot{lines_, cursor_});
    redo_stack_.clear();
}

void TextAreaState::clamp_cursor() {
    if (lines_.empty()) {
        lines_.emplace_back();
    }
    cursor_.row = std::min(cursor_.row, lines_.size() - 1uz);
    const std::size_t max_col = scan_line(lines_[cursor_.row]).size();
    cursor_.col = std::min(cursor_.col, max_col);
}

void TextAreaState::set_text(std::string_view utf8) {
    lines_.clear();
    std::size_t start = 0;
    while (start <= utf8.size()) {
        const auto nl = utf8.find('\n', start);
        std::string_view seg = (nl == std::string_view::npos)
            ? utf8.substr(start)
            : utf8.substr(start, nl - start);
        if (!seg.empty() && seg.back() == '\r') {
            seg.remove_suffix(1);
        }
        lines_.emplace_back(seg);
        if (nl == std::string_view::npos) {
            break;
        }
        start = nl + 1uz;
    }
    if (lines_.empty()) {
        lines_.emplace_back();
    }
    cursor_ = TextPos{lines_.size() - 1uz, scan_line(lines_.back()).size()};
    anchor_.reset();
    undo_stack_.clear();
    redo_stack_.clear();
}

std::string TextAreaState::text() const {
    std::string out;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (i > 0uz) {
            out.push_back('\n');
        }
        out.append(lines_[i]);
    }
    return out;
}

std::optional<std::pair<TextPos, TextPos>> TextAreaState::selection_range() const noexcept {
    if (!has_selection()) {
        return std::nullopt;
    }
    if (*anchor_ < cursor_) {
        return std::pair{*anchor_, cursor_};
    }
    return std::pair{cursor_, *anchor_};
}

std::string TextAreaState::selected_text() const {
    const auto range = selection_range();
    if (!range) {
        return {};
    }
    const auto [start, end] = *range;
    if (start.row == end.row) {
        const std::size_t b1 = byte_offset_for_col(lines_[start.row], start.col);
        const std::size_t b2 = byte_offset_for_col(lines_[start.row], end.col);
        return lines_[start.row].substr(b1, b2 - b1);
    }

    std::string out;
    out.append(lines_[start.row].substr(byte_offset_for_col(lines_[start.row], start.col)));
    for (std::size_t r = start.row + 1uz; r < end.row; ++r) {
        out.push_back('\n');
        out.append(lines_[r]);
    }
    out.push_back('\n');
    out.append(lines_[end.row].substr(0, byte_offset_for_col(lines_[end.row], end.col)));
    return out;
}

void TextAreaState::select_all() {
    if (lines_.empty()) {
        lines_.emplace_back();
    }
    anchor_ = TextPos{0, 0};
    cursor_ = TextPos{lines_.size() - 1uz, scan_line(lines_.back()).size()};
}

void TextAreaState::delete_selection_raw() {
    const auto range = selection_range();
    if (!range) {
        return;
    }
    const auto [start, end] = *range;
    const std::size_t start_b = byte_offset_for_col(lines_[start.row], start.col);
    const std::size_t end_b = byte_offset_for_col(lines_[end.row], end.col);

    if (start.row == end.row) {
        lines_[start.row].erase(start_b, end_b - start_b);
    } else {
        std::string merged = lines_[start.row].substr(0, start_b);
        merged.append(lines_[end.row].substr(end_b));
        lines_[start.row] = std::move(merged);
        lines_.erase(
            lines_.begin() + static_cast<std::ptrdiff_t>(start.row + 1uz),
            lines_.begin() + static_cast<std::ptrdiff_t>(end.row + 1uz)
        );
    }

    cursor_ = start;
    anchor_.reset();
    clamp_cursor();
}

bool TextAreaState::delete_selection() {
    if (!has_selection()) {
        return false;
    }
    push_undo();
    delete_selection_raw();
    return true;
}

void TextAreaState::insert_char(char32_t cp) {
    if (cp == U'\r' || cp == U'\n') {
        insert_newline();
        return;
    }
    insert_text(encode_utf8(cp));
}

void TextAreaState::insert_newline() {
    push_undo();
    delete_selection_raw();

    const std::size_t split_b = byte_offset_for_col(lines_[cursor_.row], cursor_.col);
    std::string tail = lines_[cursor_.row].substr(split_b);
    lines_[cursor_.row].erase(split_b);
    lines_.insert(
        lines_.begin() + static_cast<std::ptrdiff_t>(cursor_.row + 1uz),
        std::move(tail)
    );
    ++cursor_.row;
    cursor_.col = 0;
}

void TextAreaState::insert_text(std::string_view utf8) {
    if (utf8.empty()) {
        return;
    }
    push_undo();
    delete_selection_raw();

    std::size_t pos = 0;
    while (pos <= utf8.size()) {
        const auto nl = utf8.find('\n', pos);
        std::string_view part = (nl == std::string_view::npos)
            ? utf8.substr(pos)
            : utf8.substr(pos, nl - pos);
        if (!part.empty() && part.back() == '\r') {
            part.remove_suffix(1);
        }

        if (!part.empty()) {
            const std::size_t insert_b = byte_offset_for_col(lines_[cursor_.row], cursor_.col);
            const std::size_t added = scan_line(part).size();
            lines_[cursor_.row].insert(insert_b, part);
            cursor_.col += added;
        }

        if (nl == std::string_view::npos) {
            break;
        }

        const std::size_t split_b = byte_offset_for_col(lines_[cursor_.row], cursor_.col);
        std::string tail = lines_[cursor_.row].substr(split_b);
        lines_[cursor_.row].erase(split_b);
        lines_.insert(
            lines_.begin() + static_cast<std::ptrdiff_t>(cursor_.row + 1uz),
            std::move(tail)
        );
        ++cursor_.row;
        cursor_.col = 0;
        pos = nl + 1uz;
    }
}

void TextAreaState::backspace() {
    if (has_selection()) {
        delete_selection();
        return;
    }
    if (cursor_.row == 0uz && cursor_.col == 0uz) {
        return;
    }

    push_undo();
    if (cursor_.col > 0uz) {
        const auto clusters = scan_line(lines_[cursor_.row]);
        const auto& target = clusters[cursor_.col - 1uz];
        lines_[cursor_.row].erase(target.byte_start, target.byte_len);
        --cursor_.col;
    } else {
        // Merge current line onto end of previous line
        const std::size_t prev_row = cursor_.row - 1uz;
        const std::size_t prev_cols = scan_line(lines_[prev_row]).size();
        lines_[prev_row].append(lines_[cursor_.row]);
        lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(cursor_.row));
        cursor_ = TextPos{prev_row, prev_cols};
    }
}

void TextAreaState::delete_forward() {
    if (has_selection()) {
        delete_selection();
        return;
    }
    const auto clusters = scan_line(lines_[cursor_.row]);
    if (cursor_.col < clusters.size()) {
        push_undo();
        const auto& target = clusters[cursor_.col];
        lines_[cursor_.row].erase(target.byte_start, target.byte_len);
    } else if (cursor_.row + 1uz < lines_.size()) {
        push_undo();
        lines_[cursor_.row].append(lines_[cursor_.row + 1uz]);
        lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(cursor_.row + 1uz));
    }
}

void TextAreaState::begin_or_clear_selection(bool extend_selection) noexcept {
    if (extend_selection) {
        if (!anchor_.has_value()) {
            anchor_ = cursor_;
        }
    } else {
        anchor_.reset();
    }
}

void TextAreaState::move_left(bool extend_selection) {
    begin_or_clear_selection(extend_selection);
    if (cursor_.col > 0uz) {
        --cursor_.col;
    } else if (cursor_.row > 0uz) {
        --cursor_.row;
        cursor_.col = scan_line(lines_[cursor_.row]).size();
    }
}

void TextAreaState::move_right(bool extend_selection) {
    begin_or_clear_selection(extend_selection);
    const std::size_t line_cols = scan_line(lines_[cursor_.row]).size();
    if (cursor_.col < line_cols) {
        ++cursor_.col;
    } else if (cursor_.row + 1uz < lines_.size()) {
        ++cursor_.row;
        cursor_.col = 0uz;
    }
}

void TextAreaState::move_up(bool extend_selection) {
    begin_or_clear_selection(extend_selection);
    if (cursor_.row > 0uz) {
        --cursor_.row;
        clamp_cursor();
    }
}

void TextAreaState::move_down(bool extend_selection) {
    begin_or_clear_selection(extend_selection);
    if (cursor_.row + 1uz < lines_.size()) {
        ++cursor_.row;
        clamp_cursor();
    }
}

void TextAreaState::move_home(bool extend_selection) {
    begin_or_clear_selection(extend_selection);
    cursor_.col = 0uz;
}

void TextAreaState::move_end(bool extend_selection) {
    begin_or_clear_selection(extend_selection);
    cursor_.col = scan_line(lines_[cursor_.row]).size();
}

bool TextAreaState::undo() {
    if (undo_stack_.empty()) {
        return false;
    }
    redo_stack_.push_back(Snapshot{lines_, cursor_});
    Snapshot prev = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    lines_ = std::move(prev.lines);
    cursor_ = prev.cursor;
    anchor_.reset();
    clamp_cursor();
    return true;
}

bool TextAreaState::redo() {
    if (redo_stack_.empty()) {
        return false;
    }
    undo_stack_.push_back(Snapshot{lines_, cursor_});
    Snapshot next = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    lines_ = std::move(next.lines);
    cursor_ = next.cursor;
    anchor_.reset();
    clamp_cursor();
    return true;
}

bool TextAreaState::handle_event(const Event& ev) {
    if (const auto* paste = std::get_if<PasteEvent>(&ev)) {
        insert_text(paste->text);
        return true;
    }

    const auto* key = std::get_if<KeyEvent>(&ev);
    if (key == nullptr || key->kind == KeyEventKind::Release) {
        return false;
    }

    const bool shift = has_modifier(key->modifiers, KeyModifiers::Shift);

    if (key->is_ctrl(U'z')) {
        return shift ? redo() : undo();
    }
    if (key->is_ctrl(U'y')) {
        return redo();
    }
    if (key->is_ctrl(U'a')) {
        select_all();
        return true;
    }

    switch (key->code) {
        case KeyCode::Enter:
            insert_newline();
            return true;
        case KeyCode::Backspace:
            backspace();
            return true;
        case KeyCode::Delete:
            delete_forward();
            return true;
        case KeyCode::Left:
            move_left(shift);
            return true;
        case KeyCode::Right:
            move_right(shift);
            return true;
        case KeyCode::Up:
            move_up(shift);
            return true;
        case KeyCode::Down:
            move_down(shift);
            return true;
        case KeyCode::Home:
            move_home(shift);
            return true;
        case KeyCode::End:
            move_end(shift);
            return true;
        case KeyCode::Char:
            if (!has_modifier(key->modifiers, KeyModifiers::Ctrl) &&
                !has_modifier(key->modifiers, KeyModifiers::Alt) &&
                !has_modifier(key->modifiers, KeyModifiers::Super)) {
                insert_char(key->codepoint);
                return true;
            }
            break;
        default:
            break;
    }
    return false;
}

void TextArea::render(Viewport& vp) const {
    if (vp.empty() || state_ == nullptr) {
        return;
    }

    vp.record_hit(id_);
    vp.fill(style);

    const auto lines = state_->lines();
    const Size sz = vp.size();
    const TextPos cur = state_->cursor();
    const auto sel = state_->selection_range();

    const bool need_sb = show_scrollbar_ && lines.size() > sz.height && sz.width >= 6;
    const std::uint16_t usable_w = need_sb ? static_cast<std::uint16_t>(sz.width - 1U) : sz.width;

    std::uint16_t gutter_w = 0;
    if (show_line_numbers_ && usable_w >= 8) {
        const std::size_t digits = std::to_string(std::max<std::size_t>(lines.size(), 1uz)).size();
        gutter_w = static_cast<std::uint16_t>(digits + 2uz); // "12│"
    }

    const std::uint16_t text_w = (usable_w > gutter_w)
        ? static_cast<std::uint16_t>(usable_w - gutter_w)
        : 0;

    // Vertical auto-scroll keeping cursor.row visible
    std::size_t scroll_y = 0;
    if (cur.row >= sz.height) {
        scroll_y = cur.row - sz.height + 1uz;
    }
    const std::size_t max_sy = (lines.size() > sz.height) ? (lines.size() - sz.height) : 0uz;
    scroll_y = std::min(scroll_y, max_sy);

    // Horizontal auto-scroll based on cursor's display column on its line
    std::size_t scroll_x = 0;
    if (text_w > 0 && cur.row < lines.size()) {
        const auto cur_clusters = scan_line(lines[cur.row]);
        std::size_t cur_disp = 0;
        for (std::size_t i = 0; i < std::min(cur.col, cur_clusters.size()); ++i) {
            cur_disp += cur_clusters[i].width;
        }
        const std::size_t cur_w = (cur.col < cur_clusters.size())
            ? std::max<std::size_t>(cur_clusters[cur.col].width, 1uz)
            : 1uz;
        if (cur_disp + cur_w > text_w) {
            scroll_x = (cur_disp + cur_w) - text_w;
        }
    }

    const Style cur_s = cursor_style_.has_value()
        ? style.patch(*cursor_style_)
        : style.patch(Style{}.reverse());
    const Style sel_s = selection_style_.has_value()
        ? style.patch(*selection_style_)
        : style.patch(Style{}.reverse().dim());
    const Style gut_s = gutter_style_.has_value()
        ? style.patch(*gutter_style_)
        : style.patch(Style{}.dim());

    const auto is_selected = [&](std::size_t r, std::size_t c) -> bool {
        if (!sel) return false;
        const TextPos p{r, c};
        return p >= sel->first && p < sel->second;
    };

    const std::size_t visible_rows = std::min<std::size_t>(lines.size() - scroll_y, sz.height);
    for (std::size_t vr = 0; vr < visible_rows; ++vr) {
        const std::size_t r = scroll_y + vr;
        const auto y = static_cast<std::int16_t>(vr);

        if (gutter_w > 0) {
            const std::size_t num_w = gutter_w - 2uz;
            const std::string num_str = std::format("{:>{}}│", r + 1uz, num_w);
            vp.put_text(0, y, num_str, (r == cur.row && focused_) ? style.patch(Style{}.bold()) : gut_s);
        }

        if (text_w == 0) continue;

        Viewport line_vp = vp.subview(Rect{static_cast<std::int16_t>(gutter_w), y, text_w, 1});
        const auto clusters = scan_line(lines[r]);

        std::size_t disp_col = 0;
        for (std::size_t c = 0; c < clusters.size(); ++c) {
            const std::size_t next_disp = disp_col + clusters[c].width;
            if (next_disp > scroll_x && disp_col < scroll_x + text_w) {
                const auto lx = static_cast<std::int16_t>(
                    static_cast<std::int64_t>(disp_col) - static_cast<std::int64_t>(scroll_x)
                );
                Style cell_s = style;
                if (focused_ && r == cur.row && c == cur.col) {
                    cell_s = cur_s;
                } else if (is_selected(r, c)) {
                    cell_s = sel_s;
                }
                const std::string_view sv = std::string_view{lines[r]}.substr(
                    clusters[c].byte_start, clusters[c].byte_len
                );
                line_vp.put_cell(lx, 0, Grapheme{sv, clusters[c].width}, cell_s);
            }
            disp_col = next_disp;
        }

        // Render cursor at end of line if focused
        if (focused_ && r == cur.row && cur.col >= clusters.size()) {
            const auto lx = static_cast<std::int16_t>(
                static_cast<std::int64_t>(disp_col) - static_cast<std::int64_t>(scroll_x)
            );
            if (lx >= 0 && static_cast<std::uint16_t>(lx) < text_w) {
                line_vp.put_cell(lx, 0, Grapheme{" ", 1}, cur_s);
            }
        }
    }

    if (need_sb) {
        Viewport sb_vp = vp.subview(Rect{static_cast<std::int16_t>(usable_w), 0, 1, sz.height});
        Scrollbar{Direction::Vertical}
            .with_style(style)
            .content_length(lines.size())
            .viewport_length(sz.height)
            .offset(scroll_y)
            .render(sb_vp);
    }
}

} // namespace chiz

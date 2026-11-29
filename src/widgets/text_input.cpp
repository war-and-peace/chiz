module chiz;

import std;

namespace chiz {

namespace {

struct ClusterSpan {
    std::size_t byte_start;
    std::size_t byte_len;
    std::uint8_t width;
};

[[nodiscard]] std::vector<ClusterSpan> index_clusters(std::string_view sv) {
    std::vector<ClusterSpan> spans;
    for (const auto& g : graphemes(sv)) {
        spans.push_back(ClusterSpan{
            static_cast<std::size_t>(g.bytes.data() - sv.data()),
            g.bytes.size(),
            g.width
        });
    }
    return spans;
}

} // namespace

std::size_t TextInputState::grapheme_count() const {
    return index_clusters(value).size();
}

void TextInputState::set_value(std::string text) {
    value = std::move(text);
    cursor = grapheme_count();
}

void TextInputState::insert_char(char32_t cp) {
    if (cp == U'\r' || cp == U'\n') {
        return;
    }
    insert_text(encode_utf8(cp));
}

void TextInputState::insert_text(std::string_view utf8) {
    if (utf8.empty()) {
        return;
    }

    // Normalize line breaks to single spaces for single-line input.
    std::string sanitized;
    sanitized.reserve(utf8.size());
    for (const char ch : utf8) {
        if (ch == '\r') continue;
        sanitized.push_back(ch == '\n' ? ' ' : ch);
    }
    if (sanitized.empty()) {
        return;
    }

    const auto clusters = index_clusters(value);
    const std::size_t clamped = std::min(cursor, clusters.size());
    const std::size_t insert_byte = (clamped < clusters.size())
        ? clusters[clamped].byte_start
        : value.size();

    const std::size_t added_clusters = index_clusters(sanitized).size();
    value.insert(insert_byte, sanitized);
    cursor = clamped + added_clusters;
}

void TextInputState::backspace() {
    const auto clusters = index_clusters(value);
    const std::size_t clamped = std::min(cursor, clusters.size());
    if (clamped == 0uz) {
        cursor = 0;
        return;
    }
    const auto& target = clusters[clamped - 1uz];
    value.erase(target.byte_start, target.byte_len);
    cursor = clamped - 1uz;
}

void TextInputState::delete_forward() {
    const auto clusters = index_clusters(value);
    const std::size_t clamped = std::min(cursor, clusters.size());
    if (clamped >= clusters.size()) {
        cursor = clusters.size();
        return;
    }
    const auto& target = clusters[clamped];
    value.erase(target.byte_start, target.byte_len);
    cursor = clamped;
}

void TextInputState::delete_to_start() {
    const auto clusters = index_clusters(value);
    const std::size_t clamped = std::min(cursor, clusters.size());
    if (clamped == 0uz) {
        return;
    }
    const std::size_t end_byte = (clamped < clusters.size())
        ? clusters[clamped].byte_start
        : value.size();
    value.erase(0, end_byte);
    cursor = 0;
}

void TextInputState::delete_word_back() {
    const auto clusters = index_clusters(value);
    std::size_t pos = std::min(cursor, clusters.size());
    if (pos == 0uz) {
        return;
    }
    const std::size_t end_byte = (pos < clusters.size())
        ? clusters[pos].byte_start
        : value.size();

    // Skip trailing spaces before cursor, then delete previous word.
    while (pos > 0uz && std::string_view{value}.substr(clusters[pos - 1uz].byte_start, clusters[pos - 1uz].byte_len) == " ") {
        --pos;
    }
    while (pos > 0uz && std::string_view{value}.substr(clusters[pos - 1uz].byte_start, clusters[pos - 1uz].byte_len) != " ") {
        --pos;
    }

    const std::size_t start_byte = clusters[pos].byte_start;
    value.erase(start_byte, end_byte - start_byte);
    cursor = pos;
}

void TextInputState::move_left() noexcept {
    if (cursor > 0uz) {
        --cursor;
    }
}

void TextInputState::move_right() {
    const std::size_t count = grapheme_count();
    if (cursor < count) {
        ++cursor;
    }
}

void TextInputState::move_end() {
    cursor = grapheme_count();
}

bool TextInputState::handle_event(const Event& ev) {
    if (const auto* paste = std::get_if<PasteEvent>(&ev)) {
        insert_text(paste->text);
        return true;
    }

    const auto* key = std::get_if<KeyEvent>(&ev);
    if (key == nullptr || key->kind == KeyEventKind::Release) {
        return false;
    }

    if (key->code == KeyCode::Backspace) {
        backspace();
        return true;
    }
    if (key->code == KeyCode::Delete) {
        delete_forward();
        return true;
    }
    if (key->code == KeyCode::Left) {
        move_left();
        return true;
    }
    if (key->code == KeyCode::Right) {
        move_right();
        return true;
    }
    if (key->code == KeyCode::Home || key->is_ctrl(U'a')) {
        move_home();
        return true;
    }
    if (key->code == KeyCode::End || key->is_ctrl(U'e')) {
        move_end();
        return true;
    }
    if (key->is_ctrl(U'u')) {
        delete_to_start();
        return true;
    }
    if (key->is_ctrl(U'w')) {
        delete_word_back();
        return true;
    }
    if (key->code == KeyCode::Char &&
        !has_modifier(key->modifiers, KeyModifiers::Ctrl) &&
        !has_modifier(key->modifiers, KeyModifiers::Alt) &&
        !has_modifier(key->modifiers, KeyModifiers::Super)) {
        insert_char(key->codepoint);
        return true;
    }

    return false;
}

Size TextInput::measure(Size available) const noexcept {
    return Size{available.width, std::min<std::uint16_t>(1, available.height)};
}

void TextInput::render(Viewport& vp) const {
    if (vp.empty() || state_ == nullptr) {
        return;
    }

    vp.record_hit(id_);
    vp.fill(style);

    const Size sz = vp.size();
    const auto mid_y = static_cast<std::int16_t>(sz.height / 2U);
    const Style cur_s = cursor_style_.has_value()
        ? style.patch(*cursor_style_)
        : style.patch(Style{}.reverse());

    if (state_->value.empty() && !placeholder_.empty()) {
        const Style ph_s = placeholder_style_.has_value()
            ? style.patch(*placeholder_style_)
            : style.patch(Style{}.dim());
        vp.put_text(0, mid_y, placeholder_, ph_s);
        if (focused_) {
            const auto first_g = truncate_to_width(placeholder_, 1);
            if (!first_g.empty()) {
                vp.put_cell(0, mid_y, Grapheme{first_g, 1}, cur_s);
            } else {
                vp.put_cell(0, mid_y, Grapheme{" ", 1}, cur_s);
            }
        }
        return;
    }

    const auto clusters = index_clusters(state_->value);
    const std::size_t cursor_idx = std::min(state_->cursor, clusters.size());

    // Compute prefix column positions for each cluster to keep cursor visible in sz.width.
    std::vector<std::size_t> col_pos(clusters.size() + 1uz, 0uz);
    for (std::size_t i = 0; i < clusters.size(); ++i) {
        col_pos[i + 1uz] = col_pos[i] + clusters[i].width;
    }

    const std::size_t cursor_col = col_pos[cursor_idx];
    const std::size_t cursor_w = (cursor_idx < clusters.size())
        ? std::max<std::size_t>(clusters[cursor_idx].width, 1uz)
        : 1uz;

    std::size_t scroll_col = 0;
    if (cursor_col + cursor_w > sz.width) {
        scroll_col = (cursor_col + cursor_w) - sz.width;
    }

    // Render clusters visible within [scroll_col, scroll_col + sz.width)
    for (std::size_t i = 0; i < clusters.size(); ++i) {
        const std::size_t start_c = col_pos[i];
        const std::size_t end_c = col_pos[i + 1uz];
        if (end_c <= scroll_col) {
            continue;
        }
        if (start_c >= scroll_col + sz.width) {
            break;
        }
        const auto lx = static_cast<std::int16_t>(
            static_cast<std::int64_t>(start_c) - static_cast<std::int64_t>(scroll_col)
        );
        const Style cell_s = (focused_ && i == cursor_idx) ? cur_s : style;
        const std::string_view sv = std::string_view{state_->value}.substr(
            clusters[i].byte_start, clusters[i].byte_len
        );
        vp.put_cell(lx, mid_y, Grapheme{sv, clusters[i].width}, cell_s);
    }

    // Cursor at end-of-line
    if (focused_ && cursor_idx == clusters.size()) {
        const auto lx = static_cast<std::int16_t>(
            static_cast<std::int64_t>(cursor_col) - static_cast<std::int64_t>(scroll_col)
        );
        if (lx >= 0 && static_cast<std::uint16_t>(lx) < sz.width) {
            vp.put_cell(lx, mid_y, Grapheme{" ", 1}, cur_s);
        }
    }
}

} // namespace chiz

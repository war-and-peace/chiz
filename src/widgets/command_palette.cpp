module chiz;

import std;

namespace chiz {

namespace {

[[nodiscard]] constexpr char ascii_lower(char ch) noexcept {
    return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : ch;
}

[[nodiscard]] constexpr bool is_word_sep(char ch) noexcept {
    return ch == ' ' || ch == '_' || ch == '-' || ch == '/' || ch == ':';
}

[[nodiscard]] bool grapheme_ieq(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    if (a.size() == 1uz) {
        return ascii_lower(a[0]) == ascii_lower(b[0]);
    }
    return a == b;
}

} // namespace

std::optional<FuzzyMatch> fuzzy_match(
    std::string_view query,
    std::string_view candidate,
    std::size_t item_index
) {
    if (query.empty()) {
        return FuzzyMatch{item_index, 0, {}};
    }

    std::vector<std::string_view> q_clusters;
    for (const auto& g : graphemes(query)) {
        if (g.bytes != " ") {
            q_clusters.push_back(g.bytes);
        }
    }
    if (q_clusters.empty()) {
        return FuzzyMatch{item_index, 0, {}};
    }

    std::vector<std::string_view> c_clusters;
    for (const auto& g : graphemes(candidate)) {
        c_clusters.push_back(g.bytes);
    }

    std::vector<std::size_t> matched;
    matched.reserve(q_clusters.size());

    std::size_t qi = 0;
    int score = 0;
    std::optional<std::size_t> prev_match{};

    for (std::size_t ci = 0; ci < c_clusters.size() && qi < q_clusters.size(); ++ci) {
        if (!grapheme_ieq(q_clusters[qi], c_clusters[ci])) {
            continue;
        }

        int bonus = 10;
        if (ci == 0uz) {
            bonus += 20; // Prefix start bonus
        }
        if (prev_match.has_value() && ci == *prev_match + 1uz) {
            bonus += 15; // Consecutive run bonus
        }
        if (ci > 0uz && c_clusters[ci - 1uz].size() == 1uz && is_word_sep(c_clusters[ci - 1uz][0])) {
            bonus += 12; // Word boundary bonus
        }
        if (c_clusters[ci].size() == 1uz && c_clusters[ci][0] >= 'A' && c_clusters[ci][0] <= 'Z') {
            bonus += 6; // CamelCase bonus
        }

        score += bonus;
        matched.push_back(ci);
        prev_match = ci;
        ++qi;
    }

    if (qi < q_clusters.size()) {
        return std::nullopt;
    }

    // Slight preference for tighter / shorter titles
    score -= static_cast<int>(c_clusters.size());
    return FuzzyMatch{item_index, score, std::move(matched)};
}

std::vector<FuzzyMatch> CommandPaletteState::filter(
    std::span<const PaletteItem> items
) const {
    std::vector<FuzzyMatch> matches;
    matches.reserve(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (auto m = fuzzy_match(query.value, items[i].title, i); m.has_value()) {
            matches.push_back(std::move(*m));
        }
    }
    if (!query.value.empty()) {
        std::ranges::stable_sort(matches, [](const FuzzyMatch& a, const FuzzyMatch& b) {
            return a.score > b.score;
        });
    }
    return matches;
}

std::optional<std::string> CommandPaletteState::handle_event(
    const Event& ev,
    std::span<const PaletteItem> items
) {
    if (!open) {
        return std::nullopt;
    }

    const auto matches = filter(items);
    selection.clamp(matches.size());

    if (const auto* key = std::get_if<KeyEvent>(&ev)) {
        if (key->kind == KeyEventKind::Release) {
            return std::nullopt;
        }
        if (key->code == KeyCode::Escape) {
            close();
            return std::nullopt;
        }
        if (key->code == KeyCode::Enter) {
            if (!matches.empty() && selection.selected < matches.size()) {
                const std::string chosen = items[matches[selection.selected].item_index].id;
                close();
                return chosen;
            }
            close();
            return std::nullopt;
        }
        if (key->code == KeyCode::Down || key->is_ctrl(U'n')) {
            selection.select_next(matches.size());
            return std::nullopt;
        }
        if (key->code == KeyCode::Up || key->is_ctrl(U'p')) {
            selection.select_prev();
            return std::nullopt;
        }
    }

    if (query.handle_event(ev)) {
        selection.select_first();
    }
    return std::nullopt;
}

void CommandPalette::render(Viewport& vp) const {
    if (vp.empty() || state_ == nullptr || !state_->open) {
        return;
    }

    const Rect box_rect = center_rect(Rect::from_size(vp.size()), size_);
    if (box_rect.empty()) {
        return;
    }

    Viewport modal_vp = vp.subview(box_rect);
    modal_vp.record_hit(id_);

    const Style bdr_s = border_style_.has_value()
        ? style.patch(*border_style_)
        : style.patch(Style{}.bold());
    const Style hl_s = highlight_style_.has_value()
        ? style.patch(*highlight_style_)
        : style.patch(Style{}.reverse().bold());
    const Style match_s = match_style_.has_value()
        ? style.patch(*match_style_)
        : style.patch(Style{}.bold().underline());
    const Style dim_s = style.patch(Style{}.dim());

    Block frame;
    (void)frame.with_style(style)
        .border_set(BorderSet::Rounded)
        .border_style(bdr_s)
        .title(title_, Alignment::Center);
    frame.render(modal_vp);

    const Rect inner = frame.inner_area(Rect::from_size(modal_vp.size()));
    if (inner.empty()) {
        return;
    }
    Viewport inner_vp = modal_vp.subview(inner);
    const Size isz = inner_vp.size();

    // Row 0: Prompt + TextInput
    inner_vp.put_text(0, 0, "▸ ", bdr_s);
    if (isz.width > 2) {
        Viewport input_vp = inner_vp.subview(Rect{2, 0, static_cast<std::uint16_t>(isz.width - 2U), 1});
        TextInput{state_->query}
            .with_style(style)
            .placeholder(placeholder_)
            .focused(true)
            .render(input_vp);
    }

    if (isz.height < 2) {
        return;
    }

    // Row 1: Divider with match count
    const auto matches = state_->filter(items_);
    for (std::uint16_t x = 0; x < isz.width; ++x) {
        inner_vp.put_cell(static_cast<std::int16_t>(x), 1, Grapheme{"─", 1}, dim_s);
    }
    const std::string count_lbl = std::format(" {}/{} ", matches.size(), items_.size());
    const std::size_t cw = display_width(count_lbl);
    if (cw + 1uz < isz.width) {
        inner_vp.put_text(static_cast<std::int16_t>(isz.width - cw - 1uz), 1, count_lbl, dim_s);
    }

    if (isz.height < 3) {
        return;
    }

    const std::uint16_t list_h = static_cast<std::uint16_t>(isz.height - 2U);
    if (matches.empty()) {
        inner_vp.put_line(2, Line{"No matching commands", dim_s, Alignment::Center});
        return;
    }

    const std::size_t start = state_->selection.visible_offset(matches.size(), list_h);
    const std::size_t end = std::min(matches.size(), start + list_h);

    for (std::size_t i = start; i < end; ++i) {
        const auto& m = matches[i];
        const auto& item = items_[m.item_index];
        const auto row_y = static_cast<std::int16_t>(2 + (i - start));
        const bool is_sel = (i == state_->selection.selected);
        const Style row_s = is_sel ? hl_s : style;
        const Style char_hl = is_sel ? hl_s.patch(Style{}.underline()) : match_s;

        Viewport row_vp = inner_vp.subview(Rect{0, row_y, isz.width, 1});
        if (is_sel) {
            row_vp.fill(row_s);
        }

        // Right-aligned shortcut hint
        std::uint16_t title_limit = isz.width;
        if (!item.shortcut.empty()) {
            const std::size_t sw = display_width(item.shortcut);
            if (sw + 4uz < isz.width) {
                const auto sx = static_cast<std::int16_t>(isz.width - sw - 1uz);
                row_vp.put_text(sx, 0, item.shortcut, is_sel ? row_s : dim_s);
                title_limit = static_cast<std::uint16_t>(sx - 1);
            }
        }

        std::int16_t x = static_cast<std::int16_t>(row_vp.put_text(0, 0, is_sel ? "▸ " : "  ", row_s));
        std::size_t g_idx = 0;
        std::size_t m_ptr = 0;
        for (const auto& g : graphemes(item.title)) {
            if (static_cast<std::uint16_t>(x) + g.width > title_limit) {
                break;
            }
            bool is_matched = false;
            while (m_ptr < m.matched_positions.size() && m.matched_positions[m_ptr] < g_idx) {
                ++m_ptr;
            }
            if (m_ptr < m.matched_positions.size() && m.matched_positions[m_ptr] == g_idx) {
                is_matched = true;
            }
            row_vp.put_cell(x, 0, g, is_matched ? char_hl : row_s);
            x = static_cast<std::int16_t>(x + g.width);
            ++g_idx;
        }
    }
}

} // namespace chiz

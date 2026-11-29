module chiz;

import std;

namespace chiz {

namespace {

void flatten_nodes(
    std::span<const TreeNode> nodes,
    const TreeState& state,
    std::size_t depth,
    std::optional<std::size_t> parent_row,
    const std::string& ancestor_prefix,
    std::vector<VisibleTreeRow>& out
) {
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& node = nodes[i];
        const bool is_last = (i + 1uz == nodes.size());
        const bool has_kids = !node.children.empty();
        const bool is_open = has_kids && state.is_expanded(node.id);

        std::string row_prefix = ancestor_prefix;
        if (depth > 0uz) {
            row_prefix.append(is_last ? "└─ " : "├─ ");
        }

        const std::size_t row_idx = out.size();
        out.push_back(VisibleTreeRow{
            .node = &node,
            .depth = depth,
            .parent_row = parent_row,
            .has_children = has_kids,
            .expanded = is_open,
            .prefix = std::move(row_prefix),
        });

        if (is_open) {
            std::string child_prefix = ancestor_prefix;
            if (depth > 0uz) {
                child_prefix.append(is_last ? "   " : "│  ");
            }
            flatten_nodes(node.children, state, depth + 1uz, row_idx, child_prefix, out);
        }
    }
}

} // namespace

std::vector<VisibleTreeRow> TreeState::flatten(std::span<const TreeNode> roots) const {
    std::vector<VisibleTreeRow> rows;
    flatten_nodes(roots, *this, 0uz, std::nullopt, "", rows);
    return rows;
}

bool TreeState::handle_key(const KeyEvent& key, std::span<const TreeNode> roots) {
    if (key.kind == KeyEventKind::Release) {
        return false;
    }

    auto rows = flatten(roots);
    if (rows.empty()) {
        selection.selected = 0;
        return false;
    }
    selection.clamp(rows.size());

    if (key.code == KeyCode::Down || key.is_char(U'j')) {
        selection.select_next(rows.size());
        return true;
    }
    if (key.code == KeyCode::Up || key.is_char(U'k')) {
        selection.select_prev();
        return true;
    }
    if (key.code == KeyCode::Home) {
        selection.select_first();
        return true;
    }
    if (key.code == KeyCode::End) {
        selection.select_last(rows.size());
        return true;
    }

    const auto& cur = rows[selection.selected];

    if (key.code == KeyCode::Enter || key.is_char(U' ')) {
        if (cur.has_children) {
            toggle(cur.node->id);
            return true;
        }
        return false;
    }

    if (key.code == KeyCode::Right || key.is_char(U'l')) {
        if (cur.has_children) {
            if (!cur.expanded) {
                expand(cur.node->id);
            } else if (selection.selected + 1uz < rows.size()) {
                ++selection.selected;
            }
            return true;
        }
        return false;
    }

    if (key.code == KeyCode::Left || key.is_char(U'h')) {
        if (cur.has_children && cur.expanded) {
            collapse(cur.node->id);
            return true;
        }
        if (cur.parent_row.has_value()) {
            selection.selected = *cur.parent_row;
            return true;
        }
        return false;
    }

    return false;
}

void TreeView::render(Viewport& vp) const {
    if (vp.empty() || state_ == nullptr) {
        return;
    }

    vp.record_hit(id_);
    if (!style.bg.is_default()) {
        vp.fill(style);
    }

    const auto rows = state_->flatten(roots_);
    if (rows.empty()) {
        return;
    }

    const Size sz = vp.size();
    const bool need_sb = show_scrollbar_ && rows.size() > sz.height && sz.width >= 3;
    const std::uint16_t content_w = need_sb ? static_cast<std::uint16_t>(sz.width - 1U) : sz.width;

    const std::size_t start = state_->selection.visible_offset(rows.size(), sz.height);
    const std::size_t end = std::min(rows.size(), start + sz.height);

    const Style hl_s = highlight_style_.has_value()
        ? style.patch(*highlight_style_)
        : style.patch(Style{}.reverse().bold());
    const Style gd_s = guide_style_.has_value()
        ? style.patch(*guide_style_)
        : style.patch(Style{}.dim());

    Viewport content_vp = vp.subview(Rect{0, 0, content_w, sz.height});
    for (std::size_t i = start; i < end; ++i) {
        const auto& row = rows[i];
        const auto y = static_cast<std::int16_t>(i - start);
        const bool is_sel = (i == state_->selection.selected);
        const Style row_s = is_sel ? hl_s : style;
        const Style pref_s = is_sel ? hl_s : gd_s;

        Viewport row_vp = content_vp.subview(Rect{0, y, content_w, 1});
        if (is_sel) {
            row_vp.fill(row_s);
        }
        if (id_.valid()) {
            row_vp.record_hit(id_.child(static_cast<std::uint64_t>(i)));
        }

        std::int16_t x = 0;
        if (!row.prefix.empty()) {
            x = static_cast<std::int16_t>(x + row_vp.put_text(x, 0, row.prefix, pref_s));
        }

        const std::string_view icon = row.has_children
            ? (row.expanded ? "▾ " : "▸ ")
            : "• ";
        x = static_cast<std::int16_t>(x + row_vp.put_text(x, 0, icon, row_s));
        row_vp.put_text(x, 0, row.node->label, row_s);
    }

    if (need_sb) {
        Viewport sb_vp = vp.subview(Rect{static_cast<std::int16_t>(content_w), 0, 1, sz.height});
        Scrollbar{Direction::Vertical}
            .with_style(style)
            .content_length(rows.size())
            .viewport_length(sz.height)
            .offset(start)
            .render(sb_vp);
    }
}

} // namespace chiz

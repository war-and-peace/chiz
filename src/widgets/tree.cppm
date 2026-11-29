export module chiz:widgets.tree;

import std;
import :core.geometry;
import :core.style;
import :buffer;
import :input.event;
import :widgets.base;
import :widgets.controls;
import :widgets.data;
import :app.focus;

export namespace chiz {

struct TreeNode {
    std::string id{};
    std::string label{};
    std::vector<TreeNode> children{};
};

struct VisibleTreeRow {
    const TreeNode* node = nullptr;
    std::size_t depth = 0;
    std::optional<std::size_t> parent_row{};
    bool has_children = false;
    bool expanded = false;
    std::string prefix{};
};

/// Model-owned selection, scroll offset, and expanded-node set (C++23 std::flat_set) for TreeView.
struct TreeState {
    SelectionState selection{};
    std::flat_set<std::string> expanded{};

    [[nodiscard]] bool is_expanded(std::string_view id) const {
        return expanded.contains(std::string{id});
    }

    void expand(std::string_view id) {
        expanded.emplace(id);
    }

    void collapse(std::string_view id) {
        expanded.erase(std::string{id});
    }

    void toggle(std::string_view id) {
        std::string key{id};
        if (expanded.contains(key)) {
            expanded.erase(key);
        } else {
            expanded.insert(std::move(key));
        }
    }

    /// Flattens the currently visible hierarchy into rows with Unicode branch guides.
    [[nodiscard]] std::vector<VisibleTreeRow> flatten(
        std::span<const TreeNode> roots
    ) const;

    /// Handles Up/Down/j/k, Right/l (expand/enter), Left/h (collapse/parent), Enter/Space (toggle).
    bool handle_key(const KeyEvent& key, std::span<const TreeNode> roots);
};

/// Virtualized collapsible hierarchy viewer with Unicode tree branch guides and HitMap support.
class TreeView : public StyledMixin {
public:
    TreeView(std::span<const TreeNode> roots, const TreeState& state) noexcept
        : roots_{roots}, state_{&state} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& highlight_style(this Self&& self, Style s) noexcept {
        self.highlight_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& guide_style(this Self&& self, Style s) noexcept {
        self.guide_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& show_scrollbar(this Self&& self, bool show) noexcept {
        self.show_scrollbar_ = show;
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    std::span<const TreeNode> roots_{};
    const TreeState* state_ = nullptr;
    WidgetId id_{};
    std::optional<Style> highlight_style_{};
    std::optional<Style> guide_style_{};
    bool show_scrollbar_ = true;
};

static_assert(Widget<TreeView>);

} // namespace chiz

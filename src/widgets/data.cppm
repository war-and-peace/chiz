export module chiz:widgets.data;

import std;
import :core.geometry;
import :core.style;
import :text;
import :buffer;
import :layout.constraint;
import :layout.flex;
import :widgets.base;
import :widgets.controls;
import :app.focus;

export namespace chiz {

/// Model-owned selection and scroll offset state for virtualized List and Table widgets.
struct SelectionState {
    std::size_t selected = 0;
    std::size_t offset = 0;

    void clamp(std::size_t count) noexcept {
        if (count == 0uz) {
            selected = 0;
            offset = 0;
        } else {
            selected = std::min(selected, count - 1uz);
            offset = std::min(offset, count - 1uz);
        }
    }

    void select_next(std::size_t count) noexcept {
        if (count > 0uz && selected + 1uz < count) {
            ++selected;
        }
    }

    void select_prev() noexcept {
        if (selected > 0uz) {
            --selected;
        }
    }

    void select_first() noexcept {
        selected = 0;
        offset = 0;
    }

    void select_last(std::size_t count) noexcept {
        if (count > 0uz) {
            selected = count - 1uz;
        }
    }

    void page_down(std::size_t count, std::size_t page) noexcept {
        if (count == 0uz) return;
        selected = std::min(selected + std::max<std::size_t>(page, 1uz), count - 1uz);
    }

    void page_up(std::size_t page) noexcept {
        const std::size_t step = std::max<std::size_t>(page, 1uz);
        selected = (selected > step) ? (selected - step) : 0uz;
    }

    /// Computes an adjusted scroll offset that guarantees `selected` is inside `[off, off + viewport_rows)`.
    [[nodiscard]] std::size_t visible_offset(
        std::size_t count,
        std::size_t viewport_rows
    ) const noexcept {
        if (count == 0uz || viewport_rows == 0uz) {
            return 0uz;
        }
        const std::size_t sel = std::min(selected, count - 1uz);
        std::size_t off = std::min(offset, count - 1uz);
        if (sel < off) {
            off = sel;
        } else if (sel >= off + viewport_rows) {
            off = sel - viewport_rows + 1uz;
        }
        const std::size_t max_off = (count > viewport_rows) ? (count - viewport_rows) : 0uz;
        return std::min(off, max_off);
    }
};

using ListState = SelectionState;
using TableState = SelectionState;

/// Virtualized selectable list widget capable of rendering 100k+ items in O(viewport_height) time.
/// Records container `id` and per-row `id.child(row_index)` hit regions for mouse selection.
class List : public StyledMixin {
public:
    List(std::span<const std::string> items, const ListState& state) noexcept
        : items_{items}, state_{&state} {}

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
    auto&& highlight_symbol(this Self&& self, std::string_view sym) {
        self.highlight_symbol_ = std::string{sym};
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& show_scrollbar(this Self&& self, bool show) noexcept {
        self.show_scrollbar_ = show;
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    std::span<const std::string> items_{};
    const ListState* state_ = nullptr;
    WidgetId id_{};
    std::optional<Style> highlight_style_{};
    std::string highlight_symbol_{"▸ "};
    bool show_scrollbar_ = true;
};

static_assert(Widget<List>);

/// Virtualized multi-column data table with constrained column widths, headers, and row selection.
class Table : public StyledMixin {
public:
    Table(std::span<const std::vector<std::string>> rows, const TableState& state) noexcept
        : rows_{rows}, state_{&state} {}

    template <typename Self>
    constexpr auto&& id(this Self&& self, WidgetId wid) noexcept {
        self.id_ = wid;
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& headers(this Self&& self, std::vector<std::string> cols) {
        self.headers_ = std::move(cols);
        return std::forward<Self>(self);
    }

    template <typename Self>
    auto&& widths(this Self&& self, std::vector<Constraint> constraints) {
        self.widths_ = std::move(constraints);
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& column_spacing(this Self&& self, std::uint16_t gap) noexcept {
        self.col_gap_ = gap;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& header_style(this Self&& self, Style s) noexcept {
        self.header_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& highlight_style(this Self&& self, Style s) noexcept {
        self.highlight_style_ = s;
        return std::forward<Self>(self);
    }

    template <typename Self>
    constexpr auto&& show_scrollbar(this Self&& self, bool show) noexcept {
        self.show_scrollbar_ = show;
        return std::forward<Self>(self);
    }

    void render(Viewport& vp) const;

private:
    std::span<const std::vector<std::string>> rows_{};
    const TableState* state_ = nullptr;
    WidgetId id_{};
    std::vector<std::string> headers_{};
    std::vector<Constraint> widths_{};
    std::uint16_t col_gap_ = 2;
    std::optional<Style> header_style_{};
    std::optional<Style> highlight_style_{};
    bool show_scrollbar_ = true;
};

static_assert(Widget<Table>);

} // namespace chiz

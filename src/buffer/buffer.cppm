export module chiz:buffer;

import std;
import :core.geometry;
import :core.style;
import :text.grapheme;
import :text;
import :app.focus;
import :buffer.cell;

export namespace chiz {

/// Lightweight C++23 2D non-owning strided view over contiguous cell storage
/// using P2128 multidimensional subscripting (`view[y, x]`), compatible with std::mdspan semantics.
template <typename T>
class GridSpan {
public:
    constexpr GridSpan() noexcept = default;

    constexpr GridSpan(T* data, std::uint16_t rows, std::uint16_t cols, std::size_t row_stride) noexcept
        : data_{data}, rows_{rows}, cols_{cols}, stride_{row_stride} {}

    constexpr GridSpan(T* data, std::uint16_t rows, std::uint16_t cols) noexcept
        : GridSpan{data, rows, cols, cols} {}

    [[nodiscard]] constexpr std::uint16_t extent(std::size_t dim) const noexcept {
        return dim == 0 ? rows_ : cols_;
    }

    [[nodiscard]] constexpr std::uint16_t height() const noexcept { return rows_; }
    [[nodiscard]] constexpr std::uint16_t width() const noexcept { return cols_; }
    [[nodiscard]] constexpr bool empty() const noexcept { return rows_ == 0 || cols_ == 0; }

    [[nodiscard]] constexpr T& operator[](std::uint16_t y, std::uint16_t x) const noexcept {
        return data_[static_cast<std::size_t>(y) * stride_ + x];
    }

    [[nodiscard]] constexpr std::span<T> row(std::uint16_t y) const noexcept {
        return std::span<T>{data_ + static_cast<std::size_t>(y) * stride_, cols_};
    }

    [[nodiscard]] constexpr GridSpan subgrid(Rect rect) const noexcept {
        const Rect clipped = rect.intersect(Rect{0, 0, cols_, rows_});
        if (clipped.empty()) {
            return GridSpan{};
        }
        return GridSpan{
            data_ + static_cast<std::size_t>(clipped.y) * stride_ + static_cast<std::size_t>(clipped.x),
            clipped.height,
            clipped.width,
            stride_
        };
    }

private:
    T* data_ = nullptr;
    std::uint16_t rows_ = 0;
    std::uint16_t cols_ = 0;
    std::size_t stride_ = 0;
};

using GridView = GridSpan<Cell>;
using ConstGridView = GridSpan<const Cell>;

/// Flat contiguous 2D cell grid exposed via C++23 std::mdspan and multidimensional indexing.
class Buffer {
public:
    explicit Buffer(Size size = {});

    [[nodiscard]] Size size() const noexcept { return size_; }
    [[nodiscard]] bool empty() const noexcept { return size_.empty(); }

    void resize(Size new_size);
    void clear(Style style = {});

    [[nodiscard]] GridView grid() noexcept {
        return GridView{cells_.data(), size_.height, size_.width};
    }

    [[nodiscard]] ConstGridView grid() const noexcept {
        return ConstGridView{cells_.data(), size_.height, size_.width};
    }

    [[nodiscard]] Cell& operator[](std::uint16_t y, std::uint16_t x) noexcept {
        return grid()[y, x];
    }

    [[nodiscard]] const Cell& operator[](std::uint16_t y, std::uint16_t x) const noexcept {
        return grid()[y, x];
    }

    [[nodiscard]] std::span<Cell> row(std::uint16_t y) noexcept {
        return std::span<Cell>{
            cells_.data() + static_cast<std::size_t>(y) * size_.width,
            size_.width
        };
    }

    [[nodiscard]] std::span<const Cell> row(std::uint16_t y) const noexcept {
        return std::span<const Cell>{
            cells_.data() + static_cast<std::size_t>(y) * size_.width,
            size_.width
        };
    }

    [[nodiscard]] std::string_view cell_symbol(const Cell& cell) const noexcept {
        return cell.symbol(overflow_arena_);
    }

    /// Interns a hyperlink URL into this frame's deduplicated table (returns 0 for empty URL).
    [[nodiscard]] std::uint16_t intern_link(std::string_view url);

    /// Returns the OSC 8 URL attached to `cell`, or empty if none.
    [[nodiscard]] std::string_view cell_link(const Cell& cell) const noexcept {
        if (cell.link_id == 0 || cell.link_id > link_table_.size()) {
            return {};
        }
        return link_table_[static_cast<std::size_t>(cell.link_id - 1U)];
    }

    [[nodiscard]] bool cell_equals(
        const Cell& lhs,
        const Buffer& rhs_buf,
        const Cell& rhs
    ) const noexcept;

    /// Writes a single grapheme at (x, y), cleanly repairing any overwritten wide-glyph halves.
    void set_grapheme(
        std::uint16_t x,
        std::uint16_t y,
        Grapheme g,
        Style style,
        std::uint16_t link_id = 0
    );

    /// Renders the buffer grid as plain UTF-8 lines separated by '\n' (ideal for snapshot tests).
    [[nodiscard]] std::string to_plain_text() const;

    void swap(Buffer& other) noexcept {
        std::swap(size_, other.size_);
        cells_.swap(other.cells_);
        overflow_arena_.swap(other.overflow_arena_);
        link_table_.swap(other.link_table_);
    }

private:
    void clear_wide_overlap(std::uint16_t x, std::uint16_t y) noexcept;
    void write_cell_symbol(
        Cell& cell,
        std::string_view bytes,
        std::uint8_t w,
        Style style,
        std::uint16_t link_id
    );

    Size size_{};
    std::vector<Cell> cells_{};
    std::vector<std::string> overflow_arena_{};
    std::vector<std::string> link_table_{};
};

/// Non-owning, bounds-clipped drawing surface over a sub-rectangle of a Buffer.
/// Widgets draw using local (0, 0) coordinates and cannot corrupt neighboring panes.
class Viewport {
public:
    Viewport(Buffer& buffer, Rect area, HitMap* hit_map = nullptr) noexcept
        : buffer_{&buffer},
          area_{area.intersect(Rect::from_size(buffer.size()))},
          hit_map_{hit_map} {}

    [[nodiscard]] Rect area() const noexcept { return area_; }
    [[nodiscard]] Size size() const noexcept { return area_.size(); }
    [[nodiscard]] bool empty() const noexcept { return area_.empty(); }

    /// Records this Viewport's global screen bounds under `id` in the active HitMap (if any).
    void record_hit(WidgetId id) const {
        if (hit_map_ != nullptr && id.valid() && !area_.empty()) {
            hit_map_->record(id, area_);
        }
    }

    /// Records a local sub-rectangle (clipped to this Viewport) under `id` in the active HitMap.
    void record_hit(WidgetId id, Rect local_rect) const {
        if (hit_map_ != nullptr && id.valid() && !area_.empty()) {
            const Viewport sub = subview(local_rect);
            if (!sub.empty()) {
                hit_map_->record(id, sub.area());
            }
        }
    }

    [[nodiscard]] HitMap* hit_map() const noexcept { return hit_map_; }

    /// Creates a nested clipped Viewport using coordinates relative to this Viewport.
    [[nodiscard]] Viewport subview(Rect local_rect) const noexcept;

    /// Fills the entire Viewport area with spaces of the given style.
    void fill(Style style);

    /// Places a single grapheme at local coordinates (lx, ly), clipping wide glyphs at the right edge.
    void put_cell(
        std::int16_t lx,
        std::int16_t ly,
        Grapheme g,
        Style style,
        std::uint16_t link_id = 0
    );

    /// Draws UTF-8 text starting at local (lx, ly), returning the number of columns advanced.
    std::uint16_t put_text(
        std::int16_t lx,
        std::int16_t ly,
        std::string_view text,
        Style style = {},
        std::uint16_t link_id = 0
    );

    /// Draws clickable OSC 8 hyperlinked text starting at local (lx, ly).
    std::uint16_t put_link(
        std::int16_t lx,
        std::int16_t ly,
        std::string_view label,
        std::string_view url,
        Style style = {}
    );

    /// Draws a styled Span starting at local (lx, ly), returning columns advanced.
    std::uint16_t put_span(std::int16_t lx, std::int16_t ly, const Span& span);

    /// Draws a Line at local row `ly`, honoring its Alignment (Left, Center, Right).
    void put_line(std::int16_t ly, const Line& line);

    [[nodiscard]] Buffer& buffer() noexcept { return *buffer_; }
    [[nodiscard]] const Buffer& buffer() const noexcept { return *buffer_; }

private:
    Buffer* buffer_ = nullptr;
    Rect area_{};
    HitMap* hit_map_ = nullptr;
};

} // namespace chiz

export module chiz:layout.flex;

import std;
import :core.geometry;
import :text;
import :layout.constraint;

export namespace chiz {

/// One-dimensional flex/box constraint solver with exact remainder distribution,
/// gap, padding, and justification.
class FlexLayout {
public:
    explicit constexpr FlexLayout(Direction dir = Direction::Vertical) noexcept
        : direction_{dir} {}

    [[nodiscard]] static constexpr FlexLayout horizontal() noexcept {
        return FlexLayout{Direction::Horizontal};
    }

    [[nodiscard]] static constexpr FlexLayout vertical() noexcept {
        return FlexLayout{Direction::Vertical};
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& gap(this Self&& self, std::uint16_t cells) noexcept {
        self.gap_ = cells;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& padding(this Self&& self, Padding pad) noexcept {
        self.padding_ = pad;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& justify(this Self&& self, Justify mode) noexcept {
        self.justify_ = mode;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& constraints(
        this Self&& self,
        std::initializer_list<Constraint> list
    ) {
        self.constraints_.assign(list.begin(), list.end());
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& add(this Self&& self, Constraint c) {
        self.constraints_.push_back(c);
        return std::forward<Self>(self);
    }

    [[nodiscard]] Direction direction() const noexcept { return direction_; }
    [[nodiscard]] std::uint16_t gap_size() const noexcept { return gap_; }
    [[nodiscard]] Padding padding_value() const noexcept { return padding_; }
    [[nodiscard]] Justify justify_mode() const noexcept { return justify_; }
    [[nodiscard]] std::span<const Constraint> constraint_list() const noexcept {
        return constraints_;
    }

    /// Splits `area` into one Rect per configured constraint.
    /// Optional `intrinsic_sizes` supply measured sizes for `Constraint::auto_size()` slots.
    [[nodiscard]] std::vector<Rect> split(
        Rect area,
        std::span<const std::uint16_t> intrinsic_sizes = {}
    ) const;

private:
    Direction direction_ = Direction::Vertical;
    std::uint16_t gap_ = 0;
    Padding padding_{};
    Justify justify_ = Justify::Start;
    std::vector<Constraint> constraints_{};
};

/// Result of splitting a Rect with GridLayout, indexed via C++23 multidimensional `result[row, col]`.
class GridAreas {
public:
    GridAreas(std::uint16_t rows, std::uint16_t cols, std::vector<Rect> cells) noexcept
        : rows_{rows}, cols_{cols}, cells_{std::move(cells)} {}

    [[nodiscard]] std::uint16_t rows() const noexcept { return rows_; }
    [[nodiscard]] std::uint16_t cols() const noexcept { return cols_; }

    [[nodiscard]] Rect operator[](std::uint16_t row, std::uint16_t col) const noexcept {
        if (row >= rows_ || col >= cols_) {
            return Rect{};
        }
        return cells_[static_cast<std::size_t>(row) * cols_ + col];
    }

private:
    std::uint16_t rows_ = 0;
    std::uint16_t cols_ = 0;
    std::vector<Rect> cells_{};
};

/// Two-dimensional row/column constraint layout solver.
class GridLayout {
public:
    template <typename Self>
    [[nodiscard]] auto&& rows(this Self&& self, std::initializer_list<Constraint> list) {
        self.row_constraints_.assign(list.begin(), list.end());
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] auto&& cols(this Self&& self, std::initializer_list<Constraint> list) {
        self.col_constraints_.assign(list.begin(), list.end());
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& row_gap(this Self&& self, std::uint16_t cells) noexcept {
        self.row_gap_ = cells;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& col_gap(this Self&& self, std::uint16_t cells) noexcept {
        self.col_gap_ = cells;
        return std::forward<Self>(self);
    }

    template <typename Self>
    [[nodiscard]] constexpr auto&& padding(this Self&& self, Padding pad) noexcept {
        self.padding_ = pad;
        return std::forward<Self>(self);
    }

    [[nodiscard]] GridAreas split(Rect area) const;

private:
    std::vector<Constraint> row_constraints_{};
    std::vector<Constraint> col_constraints_{};
    std::uint16_t row_gap_ = 0;
    std::uint16_t col_gap_ = 0;
    Padding padding_{};
};

/// Returns a rectangle of `popup_size` (clamped to `area`) centered inside `area`.
[[nodiscard]] constexpr Rect center_rect(Rect area, Size popup_size) noexcept {
    if (area.empty()) {
        return Rect{area.x, area.y, 0, 0};
    }
    const auto w = std::min(popup_size.width, area.width);
    const auto h = std::min(popup_size.height, area.height);
    const auto x = static_cast<std::int16_t>(
        area.left() + static_cast<std::int32_t>((area.width - w) / 2U)
    );
    const auto y = static_cast<std::int16_t>(
        area.top() + static_cast<std::int32_t>((area.height - h) / 2U)
    );
    return Rect{x, y, w, h};
}

/// Anchors a rectangle of `box_size` (clamped to `area`) using horizontal Alignment and vertical Align.
[[nodiscard]] constexpr Rect anchor_rect(
    Rect area,
    Size box_size,
    Alignment horizontal,
    Align vertical
) noexcept {
    if (area.empty()) {
        return Rect{area.x, area.y, 0, 0};
    }
    const auto w = std::min(box_size.width, area.width);
    const auto h = (vertical == Align::Stretch)
        ? area.height
        : std::min(box_size.height, area.height);

    std::int32_t dx = 0;
    switch (horizontal) {
        case Alignment::Left:   dx = 0; break;
        case Alignment::Center: dx = static_cast<std::int32_t>((area.width - w) / 2U); break;
        case Alignment::Right:  dx = area.width - w; break;
    }

    std::int32_t dy = 0;
    switch (vertical) {
        case Align::Start:
        case Align::Stretch: dy = 0; break;
        case Align::Center:  dy = static_cast<std::int32_t>((area.height - h) / 2U); break;
        case Align::End:     dy = area.height - h; break;
    }

    return Rect{
        static_cast<std::int16_t>(area.left() + dx),
        static_cast<std::int16_t>(area.top() + dy),
        w,
        h
    };
}

} // namespace chiz

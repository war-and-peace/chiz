export module chiz:layout.constraint;

import std;

export namespace chiz {

enum class Direction : std::uint8_t {
    Horizontal,
    Vertical,
};

enum class Justify : std::uint8_t {
    Start,
    Center,
    End,
    SpaceBetween,
    SpaceAround,
};

enum class Align : std::uint8_t {
    Start,
    Center,
    End,
    Stretch,
};

/// Sizing rule for a single slot in a FlexLayout or GridLayout.
struct Constraint {
    enum class Kind : std::uint8_t {
        Fixed,
        Percent,
        Min,
        Max,
        Fill,
        Ratio,
        Auto,
    };

    Kind kind = Kind::Fill;
    std::uint16_t primary = 1;
    std::uint16_t secondary = 1;

    [[nodiscard]] static constexpr Constraint fixed(std::uint16_t cells) noexcept {
        return Constraint{Kind::Fixed, cells, 1};
    }

    [[nodiscard]] static constexpr Constraint percent(std::uint16_t pct) noexcept {
        return Constraint{Kind::Percent, std::min<std::uint16_t>(pct, 100), 1};
    }

    [[nodiscard]] static constexpr Constraint min(std::uint16_t cells) noexcept {
        return Constraint{Kind::Min, cells, 1};
    }

    [[nodiscard]] static constexpr Constraint max(std::uint16_t cells) noexcept {
        return Constraint{Kind::Max, cells, 1};
    }

    [[nodiscard]] static constexpr Constraint fill(std::uint16_t weight = 1) noexcept {
        return Constraint{Kind::Fill, std::max<std::uint16_t>(weight, 1), 1};
    }

    [[nodiscard]] static constexpr Constraint ratio(
        std::uint16_t numerator,
        std::uint16_t denominator
    ) noexcept {
        return Constraint{Kind::Ratio, numerator, std::max<std::uint16_t>(denominator, 1)};
    }

    [[nodiscard]] static constexpr Constraint auto_size() noexcept {
        return Constraint{Kind::Auto, 0, 1};
    }

    [[nodiscard]] constexpr bool operator==(const Constraint&) const noexcept = default;
};

} // namespace chiz

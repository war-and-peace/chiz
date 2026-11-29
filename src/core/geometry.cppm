export module chiz:core.geometry;

import std;

export namespace chiz {

struct Point {
    std::int16_t x = 0;
    std::int16_t y = 0;

    [[nodiscard]] constexpr bool operator==(const Point&) const noexcept = default;
};

struct Size {
    std::uint16_t width = 0;
    std::uint16_t height = 0;

    [[nodiscard]] constexpr bool empty() const noexcept {
        return width == 0 || height == 0;
    }

    [[nodiscard]] constexpr std::uint32_t area() const noexcept {
        return static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(height);
    }

    [[nodiscard]] constexpr bool operator==(const Size&) const noexcept = default;
};

struct Padding {
    std::uint16_t top = 0;
    std::uint16_t right = 0;
    std::uint16_t bottom = 0;
    std::uint16_t left = 0;

    [[nodiscard]] static constexpr Padding all(std::uint16_t value) noexcept {
        return Padding{value, value, value, value};
    }

    [[nodiscard]] static constexpr Padding symmetric(
        std::uint16_t vertical,
        std::uint16_t horizontal
    ) noexcept {
        return Padding{vertical, horizontal, vertical, horizontal};
    }

    [[nodiscard]] constexpr std::uint32_t horizontal() const noexcept {
        return static_cast<std::uint32_t>(left) + static_cast<std::uint32_t>(right);
    }

    [[nodiscard]] constexpr std::uint32_t vertical() const noexcept {
        return static_cast<std::uint32_t>(top) + static_cast<std::uint32_t>(bottom);
    }

    [[nodiscard]] constexpr bool operator==(const Padding&) const noexcept = default;
};

struct Rect {
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::uint16_t width = 0;
    std::uint16_t height = 0;

    [[nodiscard]] static constexpr Rect from_size(Size size) noexcept {
        return Rect{0, 0, size.width, size.height};
    }

    [[nodiscard]] constexpr Point position() const noexcept {
        return Point{x, y};
    }

    [[nodiscard]] constexpr Size size() const noexcept {
        return Size{width, height};
    }

    [[nodiscard]] constexpr std::int32_t left() const noexcept {
        return static_cast<std::int32_t>(x);
    }

    [[nodiscard]] constexpr std::int32_t top() const noexcept {
        return static_cast<std::int32_t>(y);
    }

    [[nodiscard]] constexpr std::int32_t right() const noexcept {
        return static_cast<std::int32_t>(x) + static_cast<std::int32_t>(width);
    }

    [[nodiscard]] constexpr std::int32_t bottom() const noexcept {
        return static_cast<std::int32_t>(y) + static_cast<std::int32_t>(height);
    }

    [[nodiscard]] constexpr bool empty() const noexcept {
        return width == 0 || height == 0;
    }

    [[nodiscard]] constexpr std::uint32_t area() const noexcept {
        return size().area();
    }

    [[nodiscard]] constexpr bool contains(Point p) const noexcept {
        const auto px = static_cast<std::int32_t>(p.x);
        const auto py = static_cast<std::int32_t>(p.y);
        return !empty() && px >= left() && px < right() && py >= top() && py < bottom();
    }

    [[nodiscard]] constexpr Rect intersect(Rect other) const noexcept {
        const auto x1 = std::max(left(), other.left());
        const auto y1 = std::max(top(), other.top());
        const auto x2 = std::min(right(), other.right());
        const auto y2 = std::min(bottom(), other.bottom());

        if (x2 <= x1 || y2 <= y1) {
            return Rect{0, 0, 0, 0};
        }

        return Rect{
            static_cast<std::int16_t>(x1),
            static_cast<std::int16_t>(y1),
            static_cast<std::uint16_t>(x2 - x1),
            static_cast<std::uint16_t>(y2 - y1)
        };
    }

    [[nodiscard]] constexpr Rect inset(Padding pad) const noexcept {
        if (pad.horizontal() >= width || pad.vertical() >= height) {
            return Rect{x, y, 0, 0};
        }

        const auto nx = std::clamp<std::int32_t>(
            left() + static_cast<std::int32_t>(pad.left),
            std::numeric_limits<std::int16_t>::min(),
            std::numeric_limits<std::int16_t>::max()
        );
        const auto ny = std::clamp<std::int32_t>(
            top() + static_cast<std::int32_t>(pad.top),
            std::numeric_limits<std::int16_t>::min(),
            std::numeric_limits<std::int16_t>::max()
        );

        return Rect{
            static_cast<std::int16_t>(nx),
            static_cast<std::int16_t>(ny),
            static_cast<std::uint16_t>(width - pad.horizontal()),
            static_cast<std::uint16_t>(height - pad.vertical())
        };
    }

    [[nodiscard]] constexpr std::pair<Rect, Rect> split_horizontal(std::uint16_t left_width) const noexcept {
        const auto clamped = std::min(left_width, width);
        const auto rx = static_cast<std::int16_t>(left() + static_cast<std::int32_t>(clamped));
        return {
            Rect{x, y, clamped, height},
            Rect{rx, y, static_cast<std::uint16_t>(width - clamped), height}
        };
    }

    [[nodiscard]] constexpr std::pair<Rect, Rect> split_vertical(std::uint16_t top_height) const noexcept {
        const auto clamped = std::min(top_height, height);
        const auto by = static_cast<std::int16_t>(top() + static_cast<std::int32_t>(clamped));
        return {
            Rect{x, y, width, clamped},
            Rect{x, by, width, static_cast<std::uint16_t>(height - clamped)}
        };
    }

    [[nodiscard]] constexpr bool operator==(const Rect&) const noexcept = default;
};

} // namespace chiz

template <>
struct std::formatter<chiz::Point> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }
    auto format(chiz::Point p, std::format_context& ctx) const {
        return std::format_to(ctx.out(), "({}, {})", p.x, p.y);
    }
};

template <>
struct std::formatter<chiz::Size> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }
    auto format(chiz::Size s, std::format_context& ctx) const {
        return std::format_to(ctx.out(), "{}x{}", s.width, s.height);
    }
};

template <>
struct std::formatter<chiz::Rect> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }
    auto format(chiz::Rect r, std::format_context& ctx) const {
        return std::format_to(ctx.out(), "Rect({}, {}, {}x{})", r.x, r.y, r.width, r.height);
    }
};

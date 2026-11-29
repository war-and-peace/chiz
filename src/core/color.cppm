export module chiz:core.color;

import std;

namespace chiz::detail {

[[nodiscard]] constexpr std::uint8_t hex_nibble(char ch) {
    if (ch >= '0' && ch <= '9') return static_cast<std::uint8_t>(ch - '0');
    if (ch >= 'a' && ch <= 'f') return static_cast<std::uint8_t>(10 + (ch - 'a'));
    if (ch >= 'A' && ch <= 'F') return static_cast<std::uint8_t>(10 + (ch - 'A'));
    throw std::invalid_argument("Invalid hex digit in color literal");
}

[[nodiscard]] constexpr std::uint8_t hex_byte(char hi, char lo) {
    return static_cast<std::uint8_t>((hex_nibble(hi) << 4U) | hex_nibble(lo));
}

} // namespace chiz::detail

export namespace chiz {

enum class AnsiColor : std::uint8_t {
    Black = 0,
    Red = 1,
    Green = 2,
    Yellow = 3,
    Blue = 4,
    Magenta = 5,
    Cyan = 6,
    White = 7,
    BrightBlack = 8,
    BrightRed = 9,
    BrightGreen = 10,
    BrightYellow = 11,
    BrightBlue = 12,
    BrightMagenta = 13,
    BrightCyan = 14,
    BrightWhite = 15,
};

struct Rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    [[nodiscard]] constexpr bool operator==(const Rgb&) const noexcept = default;
};

struct Color {
    enum class Kind : std::uint8_t {
        Default = 0,
        Ansi16 = 1,
        Indexed256 = 2,
        Rgb24 = 3,
    };

    Kind kind = Kind::Default;
    std::uint8_t r = 0; // Also stores Ansi16 / Indexed256 value
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    [[nodiscard]] static constexpr Color reset() noexcept {
        return Color{};
    }

    [[nodiscard]] static constexpr Color ansi(AnsiColor c) noexcept {
        return Color{Kind::Ansi16, std::to_underlying(c), 0, 0};
    }

    [[nodiscard]] static constexpr Color indexed(std::uint8_t index) noexcept {
        return Color{Kind::Indexed256, index, 0, 0};
    }

    [[nodiscard]] static constexpr Color rgb(std::uint8_t r_, std::uint8_t g_, std::uint8_t b_) noexcept {
        return Color{Kind::Rgb24, r_, g_, b_};
    }

    [[nodiscard]] static constexpr Color from_rgb(Rgb value) noexcept {
        return rgb(value.r, value.g, value.b);
    }

    [[nodiscard]] static constexpr Color from_hex(std::string_view hex) {
        if (!hex.empty() && hex.front() == '#') {
            hex.remove_prefix(1);
        }
        if (hex.size() == 3uz) {
            return rgb(
                detail::hex_byte(hex[0], hex[0]),
                detail::hex_byte(hex[1], hex[1]),
                detail::hex_byte(hex[2], hex[2])
            );
        }
        if (hex.size() == 6uz) {
            return rgb(
                detail::hex_byte(hex[0], hex[1]),
                detail::hex_byte(hex[2], hex[3]),
                detail::hex_byte(hex[4], hex[5])
            );
        }
        throw std::invalid_argument("Hex color must be 3 or 6 hex digits");
    }

    [[nodiscard]] constexpr bool is_default() const noexcept {
        return kind == Kind::Default;
    }

    [[nodiscard]] constexpr std::uint8_t index() const noexcept {
        return r;
    }

    [[nodiscard]] constexpr Rgb as_rgb() const noexcept {
        return Rgb{r, g, b};
    }

    /// Downgrade 24-bit RGB to nearest xterm 256-color palette index (16..255).
    [[nodiscard]] constexpr std::uint8_t to_ansi256() const noexcept {
        if (kind == Kind::Ansi16 || kind == Kind::Indexed256) {
            return r;
        }
        if (kind == Kind::Default) {
            return 0;
        }

        // Check grayscale ramp (232..255) vs 6x6x6 color cube (16..231)
        const auto cube_idx = [](std::uint8_t c) constexpr -> std::uint8_t {
            if (c < 48) return 0;
            if (c < 115) return 1;
            return static_cast<std::uint8_t>((c - 35) / 40);
        };
        constexpr std::array<std::uint8_t, 6> cube_levels{0, 95, 135, 175, 215, 255};

        const auto cr = cube_idx(r);
        const auto cg = cube_idx(g);
        const auto cb = cube_idx(b);
        const auto cube_color = static_cast<std::uint8_t>(16 + 36 * cr + 6 * cg + cb);

        const auto dr = static_cast<int>(r) - static_cast<int>(cube_levels[cr]);
        const auto dg = static_cast<int>(g) - static_cast<int>(cube_levels[cg]);
        const auto db = static_cast<int>(b) - static_cast<int>(cube_levels[cb]);
        const int cube_dist = dr * dr + dg * dg + db * db;

        const int avg = (static_cast<int>(r) + static_cast<int>(g) + static_cast<int>(b)) / 3;
        const int gray_step = std::clamp((avg - 8) / 10, 0, 23);
        const int gray_val = 8 + gray_step * 10;
        const int gr = static_cast<int>(r) - gray_val;
        const int gg = static_cast<int>(g) - gray_val;
        const int gb = static_cast<int>(b) - gray_val;
        const int gray_dist = gr * gr + gg * gg + gb * gb;

        return gray_dist < cube_dist
            ? static_cast<std::uint8_t>(232 + gray_step)
            : cube_color;
    }

    /// Downgrade any color to the nearest standard 16-color ANSI palette entry.
    [[nodiscard]] constexpr AnsiColor to_ansi16() const noexcept {
        if (kind == Kind::Ansi16) {
            return static_cast<AnsiColor>(r & 0x0FU);
        }
        if (kind == Kind::Indexed256) {
            if (r < 16) {
                return static_cast<AnsiColor>(r);
            }
            if (r >= 232) {
                return (r >= 244) ? AnsiColor::BrightWhite : AnsiColor::BrightBlack;
            }
            const int c = r - 16;
            const std::uint8_t rv = static_cast<std::uint8_t>((c / 36) * 51);
            const std::uint8_t gv = static_cast<std::uint8_t>(((c / 6) % 6) * 51);
            const std::uint8_t bv = static_cast<std::uint8_t>((c % 6) * 51);
            return rgb(rv, gv, bv).to_ansi16();
        }
        if (kind == Kind::Default) {
            return AnsiColor::White;
        }
        const bool hi_r = r >= 128;
        const bool hi_g = g >= 128;
        const bool hi_b = b >= 128;
        const bool bright = (r >= 192 || g >= 192 || b >= 192);
        const std::uint8_t base = static_cast<std::uint8_t>(
            (hi_r ? 1U : 0U) | (hi_g ? 2U : 0U) | (hi_b ? 4U : 0U)
        );
        return static_cast<AnsiColor>(base + (bright ? 8U : 0U));
    }

    /// Linearly blend two 24-bit RGB colors (`t` in [0.0, 1.0]).
    [[nodiscard]] static constexpr Color lerp(Color a, Color b, float t) noexcept {
        const float clamped = std::clamp(t, 0.0f, 1.0f);
        const auto mix = [clamped](std::uint8_t lhs, std::uint8_t rhs) constexpr -> std::uint8_t {
            const float v = static_cast<float>(lhs)
                + (static_cast<float>(rhs) - static_cast<float>(lhs)) * clamped;
            return static_cast<std::uint8_t>(v + 0.5f);
        };
        return rgb(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b));
    }

    // Named standard colors
    static constexpr Color black() noexcept { return ansi(AnsiColor::Black); }
    static constexpr Color red() noexcept { return ansi(AnsiColor::Red); }
    static constexpr Color green() noexcept { return ansi(AnsiColor::Green); }
    static constexpr Color yellow() noexcept { return ansi(AnsiColor::Yellow); }
    static constexpr Color blue() noexcept { return ansi(AnsiColor::Blue); }
    static constexpr Color magenta() noexcept { return ansi(AnsiColor::Magenta); }
    static constexpr Color cyan() noexcept { return ansi(AnsiColor::Cyan); }
    static constexpr Color white() noexcept { return ansi(AnsiColor::White); }
    static constexpr Color bright_black() noexcept { return ansi(AnsiColor::BrightBlack); }
    static constexpr Color bright_red() noexcept { return ansi(AnsiColor::BrightRed); }
    static constexpr Color bright_green() noexcept { return ansi(AnsiColor::BrightGreen); }
    static constexpr Color bright_yellow() noexcept { return ansi(AnsiColor::BrightYellow); }
    static constexpr Color bright_blue() noexcept { return ansi(AnsiColor::BrightBlue); }
    static constexpr Color bright_magenta() noexcept { return ansi(AnsiColor::BrightMagenta); }
    static constexpr Color bright_cyan() noexcept { return ansi(AnsiColor::BrightCyan); }
    static constexpr Color bright_white() noexcept { return ansi(AnsiColor::BrightWhite); }

    [[nodiscard]] constexpr bool operator==(const Color&) const noexcept = default;
};

static_assert(sizeof(Color) == 4uz, "Color must remain a compact 4-byte value type");

namespace literals {

[[nodiscard]] consteval Color operator""_rgb(const char* str, std::size_t len) {
    return Color::from_hex(std::string_view{str, len});
}

} // namespace literals

} // namespace chiz

template <>
struct std::formatter<chiz::Color> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

    auto format(chiz::Color c, std::format_context& ctx) const {
        switch (c.kind) {
            case chiz::Color::Kind::Default:
                return std::format_to(ctx.out(), "Default");
            case chiz::Color::Kind::Ansi16:
                return std::format_to(ctx.out(), "Ansi({})", c.r);
            case chiz::Color::Kind::Indexed256:
                return std::format_to(ctx.out(), "Idx({})", c.r);
            case chiz::Color::Kind::Rgb24:
                return std::format_to(ctx.out(), "#{:02x}{:02x}{:02x}", c.r, c.g, c.b);
        }
        std::unreachable();
    }
};

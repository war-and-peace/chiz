#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

TEST_CASE("Geometry Rect operations are exact and overflow-safe", "[core][geometry]") {
    constexpr Rect a{10, 5, 20, 10};
    constexpr Rect b{25, 10, 15, 10};

    REQUIRE(a.left() == 10);
    REQUIRE(a.top() == 5);
    REQUIRE(a.right() == 30);
    REQUIRE(a.bottom() == 15);
    REQUIRE(a.area() == 200U);
    REQUIRE_FALSE(a.empty());

    REQUIRE(a.contains({10, 5}));
    REQUIRE(a.contains({29, 14}));
    REQUIRE_FALSE(a.contains({30, 14}));
    REQUIRE_FALSE(a.contains({29, 15}));
    REQUIRE_FALSE(a.contains({9, 5}));

    constexpr Rect overlap = a.intersect(b);
    REQUIRE(overlap == Rect{25, 10, 5, 5});

    constexpr Rect disjoint{100, 100, 5, 5};
    REQUIRE(a.intersect(disjoint).empty());

    constexpr Rect padded = a.inset(Padding::symmetric(2, 3));
    REQUIRE(padded == Rect{13, 7, 14, 6});

    constexpr Rect over_padded = a.inset(Padding::all(10));
    REQUIRE(over_padded.empty());

    constexpr auto hsplit = a.split_horizontal(8);
    const auto [left, right] = hsplit;
    REQUIRE(left == Rect{10, 5, 8, 10});
    REQUIRE(right == Rect{18, 5, 12, 10});

    constexpr auto vsplit = a.split_vertical(4);
    const auto [top, bottom] = vsplit;
    REQUIRE(top == Rect{10, 5, 20, 4});
    REQUIRE(bottom == Rect{10, 9, 20, 6});

    REQUIRE(std::format("{}", a) == "Rect(10, 5, 20x10)");
}

TEST_CASE("Color literals, interpolation, and ANSI 256 downgrade", "[core][color]") {
    constexpr Color catppuccin_blue = "#89b4fa"_rgb;
    static_assert(catppuccin_blue.kind == Color::Kind::Rgb24);
    static_assert(catppuccin_blue.as_rgb() == Rgb{0x89, 0xb4, 0xfa});

    constexpr Color short_white = "#fff"_rgb;
    static_assert(short_white.as_rgb() == Rgb{0xff, 0xff, 0xff});

    REQUIRE(std::format("{}", catppuccin_blue) == "#89b4fa");
    REQUIRE(std::format("{}", Color::reset()) == "Default");
    REQUIRE(std::format("{}", Color::cyan()) == "Ansi(6)");

    constexpr Color mid = Color::lerp("#000000"_rgb, "#ffffff"_rgb, 0.5f);
    REQUIRE(mid.r == 128);
    REQUIRE(mid.g == 128);
    REQUIRE(mid.b == 128);

    // Pure red maps to xterm cube index 196 (16 + 36*5 + 0 + 0)
    REQUIRE("#ff0000"_rgb.to_ansi256() == 196);
    // Mid-gray maps into the grayscale ramp (232..255)
    const auto gray_idx = "#808080"_rgb.to_ansi256();
    REQUIRE(gray_idx >= 232);
    REQUIRE(gray_idx <= 255);

    REQUIRE_THROWS_AS(Color::from_hex("#zzzzzz"), std::invalid_argument);
    REQUIRE_THROWS_AS(Color::from_hex("#1234"), std::invalid_argument);
}

TEST_CASE("Style composition and deducing-this StyledMixin", "[core][style]") {
    constexpr Style base = Style{}
        .with_fg(Color::white())
        .with_bg("#1e1e2e"_rgb)
        .bold();

    constexpr Style overlay = Style{}
        .with_fg("#a6e3a1"_rgb)
        .italic()
        .remove(Modifier::Bold);

    constexpr Style merged = base | overlay;
    REQUIRE(merged.fg == "#a6e3a1"_rgb);
    REQUIRE(merged.bg == "#1e1e2e"_rgb);
    REQUIRE_FALSE(merged.has(Modifier::Bold));
    REQUIRE(merged.has(Modifier::Italic));

    struct FakeButton : StyledMixin {
        std::string text;
    };

    const auto btn = FakeButton{{}, "Submit"}
        .fg("#cdd6f4"_rgb)
        .bg("#313244"_rgb)
        .bold()
        .italic();

    REQUIRE(btn.text == "Submit");
    REQUIRE(btn.style.fg == "#cdd6f4"_rgb);
    REQUIRE(btn.style.bg == "#313244"_rgb);
    REQUIRE(btn.style.has(Modifier::Bold));
    REQUIRE(btn.style.has(Modifier::Italic));
}

TEST_CASE("Error and Result monadic operations", "[core][error]") {
    const auto parse_positive = [](int v) -> Result<int> {
        if (v <= 0) {
            return make_error(ErrorCode::InvalidArgument, "expected positive integer");
        }
        return v;
    };

    const auto ok = parse_positive(21).transform([](int v) { return v * 2; });
    REQUIRE(ok.has_value());
    REQUIRE(*ok == 42);

    const auto bad = parse_positive(-1);
    REQUIRE_FALSE(bad.has_value());
    REQUIRE(bad.error().code == ErrorCode::InvalidArgument);
    REQUIRE(std::format("{}", bad.error()) == "[InvalidArgument] expected positive integer");
}

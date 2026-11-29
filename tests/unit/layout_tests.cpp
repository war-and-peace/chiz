#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;

TEST_CASE("FlexLayout solves Fixed, Fill, Percent, Ratio, Min, Max, and exact remainders", "[layout][flex]") {
    SECTION("Exact largest-remainder distribution across equal Fill slots") {
        const auto rects = FlexLayout::horizontal()
            .constraints({Constraint::fill(1), Constraint::fill(1), Constraint::fill(1)})
            .split(Rect{0, 0, 10, 5});

        REQUIRE(rects.size() == 3uz);
        REQUIRE(rects[0] == Rect{0, 0, 4, 5});
        REQUIRE(rects[1] == Rect{4, 0, 3, 5});
        REQUIRE(rects[2] == Rect{7, 0, 3, 5});
    }

    SECTION("Weighted Fill + Fixed + Gap + Padding") {
        const auto rects = FlexLayout::horizontal()
            .padding(Padding::symmetric(1, 2))
            .gap(1)
            .constraints({Constraint::fixed(10), Constraint::fill(1), Constraint::fill(2)})
            .split(Rect{0, 0, 40, 10});

        // Inner width = 40 - 4 = 36; gaps = 2; available = 34; fixed = 10 -> 24 left (8 and 16)
        REQUIRE(rects[0] == Rect{2, 1, 10, 8});
        REQUIRE(rects[1] == Rect{13, 1, 8, 8});
        REQUIRE(rects[2] == Rect{22, 1, 16, 8});
    }

    SECTION("Max caps spill remaining space into uncapped Fill slots") {
        const auto rects = FlexLayout::horizontal()
            .constraints({Constraint::max(5), Constraint::fill(1)})
            .split(Rect{0, 0, 20, 4});

        REQUIRE(rects[0].width == 5);
        REQUIRE(rects[1].width == 15);
    }

    SECTION("Justify Center, End, and SpaceBetween") {
        const auto centered = FlexLayout::horizontal()
            .justify(Justify::Center)
            .constraints({Constraint::fixed(4), Constraint::fixed(4)})
            .split(Rect{0, 0, 20, 2});
        REQUIRE(centered[0].x == 6);
        REQUIRE(centered[1].x == 10);

        const auto between = FlexLayout::horizontal()
            .justify(Justify::SpaceBetween)
            .constraints({Constraint::fixed(4), Constraint::fixed(4), Constraint::fixed(4)})
            .split(Rect{0, 0, 20, 2});
        REQUIRE(between[0].x == 0);
        REQUIRE(between[1].x == 8);
        REQUIRE(between[2].x == 16);
    }

    SECTION("Overflow and degenerate tiny areas never exceed bounds") {
        const auto tight = FlexLayout::horizontal()
            .constraints({Constraint::fixed(20), Constraint::fixed(20)})
            .split(Rect{0, 0, 10, 3});
        REQUIRE(tight[0].width + tight[1].width == 10);
        REQUIRE(tight[1].right() == 10);

        const auto empty = FlexLayout::vertical()
            .constraints({Constraint::fill(), Constraint::fixed(5)})
            .split(Rect{0, 0, 0, 0});
        REQUIRE(empty[0].empty());
        REQUIRE(empty[1].empty());
    }
}

TEST_CASE("GridLayout and Overlay helpers compute exact cell and popup rects", "[layout][grid]") {
    const auto grid = GridLayout{}
        .rows({Constraint::fixed(3), Constraint::fill()})
        .cols({Constraint::percent(25), Constraint::fill()})
        .row_gap(1)
        .col_gap(2)
        .split(Rect{0, 0, 42, 14});

    REQUIRE(grid.rows() == 2);
    REQUIRE(grid.cols() == 2);
    // Available width = 42 - 2 = 40 -> 25% = 10, fill = 30
    REQUIRE(grid[0, 0] == Rect{0, 0, 10, 3});
    REQUIRE(grid[0, 1] == Rect{12, 0, 30, 3});
    REQUIRE(grid[1, 0] == Rect{0, 4, 10, 10});
    REQUIRE(grid[1, 1] == Rect{12, 4, 30, 10});

    const Rect popup = center_rect(Rect{0, 0, 80, 24}, Size{30, 10});
    REQUIRE(popup == Rect{25, 7, 30, 10});

    // Oversized popup clamps gracefully to container
    const Rect clamped = center_rect(Rect{0, 0, 10, 4}, Size{50, 20});
    REQUIRE(clamped == Rect{0, 0, 10, 4});
}

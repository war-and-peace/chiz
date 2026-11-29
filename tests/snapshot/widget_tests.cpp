#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

TEST_CASE("Block renders Unicode borders, aligned titles, and inner child", "[widgets][block]") {
    Buffer buf{{12, 4}};
    Viewport vp{buf, Rect::from_size(buf.size())};

    const auto box = Block{}
        .title("Test", Alignment::Center)
        .border_set(BorderSet::Rounded)
        .child(Paragraph{"Hi"}.align(Alignment::Center));

    box.render(vp);

    REQUIRE(
        buf.to_plain_text() ==
        "╭───Test───╮\n"
        "│    Hi    │\n"
        "│          │\n"
        "╰──────────╯"
    );
}

TEST_CASE("Paragraph wraps, scrolls, and reports intrinsic size for Constraint::auto_size", "[widgets][paragraph]") {
    Buffer buf{{10, 5}};
    Viewport vp{buf, Rect::from_size(buf.size())};

    const auto root = VStack{}
        .child(Paragraph{"hello world"}.wrap(true), Constraint::auto_size())
        .child(Rule::horizontal(), Constraint::fixed(1))
        .child(Paragraph{"line1\nline2\nline3"}.scroll(1), Constraint::fill());

    root.render(vp);

    REQUIRE(
        buf.to_plain_text() ==
        "hello     \n"
        "world     \n"
        "──────────\n"
        "line2     \n"
        "line3     "
    );
}

TEST_CASE("Rule and Gauge render crisp dividers and 1/8th sub-cell progress bars", "[widgets][primitives]") {
    SECTION("Labeled horizontal Rule") {
        Buffer buf{{12, 1}};
        Viewport vp{buf, Rect::from_size(buf.size())};
        Rule::horizontal("CPU").render(vp);
        REQUIRE(buf.to_plain_text() == "─── CPU ────");
    }

    SECTION("Gauge 0%, 50%, 100%, and fractional eighth block") {
        Buffer buf{{10, 3}};
        Viewport vp{buf, Rect::from_size(buf.size())};

        const auto stack = VStack{}
            .child(Gauge{}.ratio(0.0).show_percent(false), Constraint::fixed(1))
            .child(Gauge{}.ratio(0.5).show_percent(false), Constraint::fixed(1))
            .child(Gauge{}.ratio(0.25).show_percent(false), Constraint::fixed(1));

        stack.render(vp);

        // Width 10: 0% -> 10 tracks; 50% -> 5 full + 5 tracks; 25% -> 2.5 cells = 2 full + half block '▌' + 7 tracks
        REQUIRE(
            buf.to_plain_text() ==
            "░░░░░░░░░░\n"
            "█████░░░░░\n"
            "██▌░░░░░░░"
        );
    }
}

TEST_CASE("ZStack layers centered overlays cleanly over base content", "[widgets][zstack]") {
    Buffer buf{{10, 5}};
    Viewport vp{buf, Rect::from_size(buf.size())};

    const auto view = ZStack{}
        .layer(Block{}.border_set(BorderSet::Plain))
        .centered(
            Block{}.border_set(BorderSet::Double).child(Paragraph{"OK"}),
            Size{4, 3}
        );

    view.render(vp);

    REQUIRE(
        buf.to_plain_text() ==
        "┌────────┐\n"
        "│  ╔══╗  │\n"
        "│  ║OK║  │\n"
        "│  ╚══╝  │\n"
        "└────────┘"
    );
}

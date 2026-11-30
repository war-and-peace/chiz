#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

import std;
import chiz;

TEST_CASE("OSC 10/11 color query formatting and XParseColor parsing", "[phase9][osc]") {
    CHECK(chiz::format_osc_color_query(10) == "\x1b]10;?\x1b\\");
    CHECK(chiz::format_osc_color_query(11) == "\x1b]11;?\x1b\\");
    CHECK(chiz::format_dsr_cursor_query() == "\x1b[6n");

    // 16-bit per channel (most terminals: kitty, alacritty, ghostty, xterm)
    const auto mocha_bg = chiz::parse_osc_rgb_spec("rgb:1e1e/1e1e/2e2e");
    REQUIRE(mocha_bg.has_value());
    CHECK(*mocha_bg == chiz::Color::rgb(0x1e, 0x1e, 0x2e));

    // 8-bit per channel
    const auto white = chiz::parse_osc_rgb_spec("rgb:ff/80/00");
    REQUIRE(white.has_value());
    CHECK(*white == chiz::Color::rgb(0xff, 0x80, 0x00));

    // 4-bit per channel (nibble replicated: 0 -> 0x00, 8 -> 0x88, f -> 0xff)
    const auto nibble = chiz::parse_osc_rgb_spec("rgb:0/8/f");
    REQUIRE(nibble.has_value());
    CHECK(*nibble == chiz::Color::rgb(0x00, 0x88, 0xff));

    // Hex `#RRGGBB` and `#RRRRGGGGBBBB`
    const auto latte_bg = chiz::parse_osc_rgb_spec("#eff1f5");
    REQUIRE(latte_bg.has_value());
    CHECK(*latte_bg == chiz::Color::rgb(0xef, 0xf1, 0xf5));

    const auto hex12 = chiz::parse_osc_rgb_spec("#1e1e1e1e2e2e");
    REQUIRE(hex12.has_value());
    CHECK(*hex12 == chiz::Color::rgb(0x1e, 0x1e, 0x2e));

    // Invalid inputs
    CHECK_FALSE(chiz::parse_osc_rgb_spec("").has_value());
    CHECK_FALSE(chiz::parse_osc_rgb_spec("rgb:12/34").has_value());
    CHECK_FALSE(chiz::parse_osc_rgb_spec("rgb:zz/00/00").has_value());
    CHECK_FALSE(chiz::parse_osc_rgb_spec("#12345").has_value());
    CHECK_FALSE(chiz::parse_osc_rgb_spec("not-a-color").has_value());
}

TEST_CASE("Relative luminance, polarity detection, and Theme::adaptive", "[phase9][theme]") {
    const auto black = chiz::Color::rgb(0, 0, 0);
    const auto white = chiz::Color::rgb(255, 255, 255);
    const auto mocha_bg = chiz::Color::rgb(0x1e, 0x1e, 0x2e);
    const auto latte_bg = chiz::Color::rgb(0xef, 0xf1, 0xf5);

    CHECK(chiz::relative_luminance(black) == Catch::Approx(0.0).margin(1e-6));
    CHECK(chiz::relative_luminance(white) == Catch::Approx(1.0).margin(1e-6));
    CHECK(chiz::relative_luminance(mocha_bg) < 0.1);
    CHECK(chiz::relative_luminance(latte_bg) > 0.8);

    CHECK(chiz::detect_polarity(mocha_bg) == chiz::ThemePolarity::Dark);
    CHECK(chiz::detect_polarity(latte_bg) == chiz::ThemePolarity::Light);

    // Light terminal background selects catppuccin-latte
    const chiz::TerminalColors light_term{
        .foreground = chiz::Color::rgb(0x4c, 0x4f, 0x69),
        .background = latte_bg,
    };
    const auto light_theme = chiz::Theme::adaptive(light_term, chiz::ColorSupport::TrueColor);
    CHECK(light_theme.name() == "catppuccin-latte");

    // Dark terminal background selects catppuccin-mocha
    const chiz::TerminalColors dark_term{
        .foreground = chiz::Color::rgb(0xcd, 0xd6, 0xf4),
        .background = mocha_bg,
    };
    const auto dark_theme = chiz::Theme::adaptive(dark_term, chiz::ColorSupport::TrueColor);
    CHECK(dark_theme.name() == "catppuccin-mocha");

    // Unknown background falls back to dark theme
    const auto fallback_theme = chiz::Theme::adaptive(chiz::TerminalColors{}, chiz::ColorSupport::TrueColor);
    CHECK(fallback_theme.name() == "catppuccin-mocha");

    // ColorSupport downgrade is applied to adaptive themes
    const auto ansi16_theme = chiz::Theme::adaptive(light_term, chiz::ColorSupport::Ansi16);
    CHECK(ansi16_theme.name() == "catppuccin-latte");
    CHECK(ansi16_theme.fg(chiz::ThemeToken::Accent).kind == chiz::Color::Kind::Ansi16);
}

TEST_CASE("VtParser decodes OSC 10/11 and CPR responses without leaking key events", "[phase9][input]") {
    chiz::VtParser parser;
    std::vector<chiz::Event> events;

    SECTION("OSC 10 (ST) and OSC 11 (BEL) split one byte at a time") {
        const std::string_view wire =
            "\x1b]10;rgb:4c4c/4f4f/6969\x1b\\"
            "\x1b]11;rgb:efef/f1f1/f5f5\x07"
            "x";

        for (char c : wire) {
            parser.feed(std::string_view{&c, 1}, events);
        }

        // Only 'x' should appear as a user event; OSC replies must not leak.
        REQUIRE(events.size() == 1);
        const auto* ke = std::get_if<chiz::KeyEvent>(&events[0]);
        REQUIRE(ke != nullptr);
        CHECK(ke->is_char(U'x'));

        const auto responses = parser.take_responses();
        REQUIRE(responses.size() == 2);
        CHECK(responses[0].kind == chiz::TerminalResponse::Kind::ForegroundColor);
        CHECK(responses[0].color == chiz::Color::rgb(0x4c, 0x4f, 0x69));
        CHECK(responses[1].kind == chiz::TerminalResponse::Kind::BackgroundColor);
        CHECK(responses[1].color == chiz::Color::rgb(0xef, 0xf1, 0xf5));
        CHECK(parser.take_responses().empty());
    }

    SECTION("CPR decoding vs Shift+F3 disambiguation") {
        // Multi-row CPR is always unambiguous (row 15, col 4 -> 0-based (3, 14))
        parser.feed("\x1b[15;4R", events);
        CHECK(events.empty());
        {
            const auto responses = parser.take_responses();
            REQUIRE(responses.size() == 1);
            CHECK(responses[0].kind == chiz::TerminalResponse::Kind::CursorPosition);
            CHECK(responses[0].position == chiz::Point{3, 14});
        }

        // Row 1 without expect_cpr: \x1b[1;2R is Shift+F3
        parser.set_expect_cpr(false);
        parser.feed("\x1b[1;2R", events);
        CHECK(parser.take_responses().empty());
        REQUIRE(events.size() == 1);
        const auto* f3 = std::get_if<chiz::KeyEvent>(&events[0]);
        REQUIRE(f3 != nullptr);
        CHECK(f3->code == chiz::KeyCode::F3);
        CHECK(chiz::has_modifier(f3->modifiers, chiz::KeyModifiers::Shift));

        // Row 1 WITH expect_cpr: \x1b[1;5R is CPR (row 0, col 4)
        events.clear();
        parser.set_expect_cpr(true);
        parser.feed("\x1b[1;5R", events);
        CHECK(events.empty());
        const auto responses = parser.take_responses();
        REQUIRE(responses.size() == 1);
        CHECK(responses[0].kind == chiz::TerminalResponse::Kind::CursorPosition);
        CHECK(responses[0].position == chiz::Point{4, 0});
    }
}

TEST_CASE("DiffRenderer anchors inline cursor coordinates using origin_row", "[phase9][renderer]") {
    chiz::MemoryBackend backend{chiz::Size{40, 24}};
    chiz::DiffRenderer renderer;
    renderer.set_origin_row(10);
    CHECK(renderer.origin_row() == 10);

    {
        auto vp = renderer.begin_frame(chiz::Size{40, 3});
        vp.put_text(0, 0, "Header", chiz::Style{});
        vp.put_text(0, 1, "Body", chiz::Style{});
        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
    }

    // 0-based origin_row=10 maps buffer row 0 -> 1-based ANSI row 11, row 1 -> row 12.
    const std::string_view frame1 = backend.output();
    CHECK(frame1.find("\x1b[11;1H") != std::string_view::npos);
    CHECK(frame1.find("\x1b[12;1H") != std::string_view::npos);
    CHECK(frame1.find("\x1b[1;1H") == std::string_view::npos);

    // Subsequent diff frame updates only row 1 at ANSI row 12.
    backend.clear_output();
    {
        auto vp = renderer.begin_frame(chiz::Size{40, 3});
        vp.put_text(0, 0, "Header", chiz::Style{});
        vp.put_text(0, 1, "Done!!", chiz::Style{});
        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
    }

    const std::string_view frame2 = backend.output();
    CHECK(frame2.find("\x1b[12;1H") != std::string_view::npos);
    CHECK(frame2.find("\x1b[11;1H") == std::string_view::npos);
}

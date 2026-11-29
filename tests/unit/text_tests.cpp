#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

TEST_CASE("Grapheme segmentation and East Asian / Emoji display widths", "[text][unicode]") {
    SECTION("ASCII and combining diacritics") {
        // "e" + U+0301 COMBINING ACUTE ACCENT = 1 grapheme cluster, width 1
        const std::string combining = "e\xCC\x81";
        std::vector<Grapheme> clusters;
        for (const auto& g : graphemes(combining)) {
            clusters.push_back(g);
        }
        REQUIRE(clusters.size() == 1uz);
        REQUIRE(clusters[0].bytes == combining);
        REQUIRE(clusters[0].width == 1);
        REQUIRE(display_width(combining) == 1uz);
    }

    SECTION("CJK wide characters") {
        const std::string cjk = "日本語";
        std::vector<Grapheme> clusters;
        for (const auto& g : graphemes(cjk)) {
            clusters.push_back(g);
        }
        REQUIRE(clusters.size() == 3uz);
        REQUIRE(clusters[0].width == 2);
        REQUIRE(clusters[1].width == 2);
        REQUIRE(clusters[2].width == 2);
        REQUIRE(display_width(cjk) == 6uz);
    }

    SECTION("Regional indicator flag and long ZWJ emoji sequence") {
        const std::string flag = "🇺🇿";
        REQUIRE(display_width(flag) == 2uz);

        // Family ZWJ emoji is 25 UTF-8 bytes (> Cell::kInlineCapacity = 16)
        const std::string family = "👨‍👩‍👧‍👦";
        REQUIRE(family.size() > Cell::kInlineCapacity);
        std::vector<Grapheme> clusters;
        for (const auto& g : graphemes(family)) {
            clusters.push_back(g);
        }
        REQUIRE(clusters.size() == 1uz);
        REQUIRE(clusters[0].width == 2);
    }

    SECTION("Invalid UTF-8 bytes are handled safely without stalling") {
        const std::string malformed = "\xFF\xFE" "ok";
        REQUIRE(display_width(malformed) == 4uz);
    }

    SECTION("truncate_to_width never splits wide glyphs") {
        const std::string mixed = "A日本B";
        REQUIRE(truncate_to_width(mixed, 0) == "");
        REQUIRE(truncate_to_width(mixed, 1) == "A");
        REQUIRE(truncate_to_width(mixed, 2) == "A");      // '日' needs 2 cols
        REQUIRE(truncate_to_width(mixed, 3) == "A日");
        REQUIRE(truncate_to_width(mixed, 4) == "A日");
        REQUIRE(truncate_to_width(mixed, 5) == "A日本");
        REQUIRE(truncate_to_width(mixed, 6) == "A日本B");
    }
}

TEST_CASE("Rich text wrapping preserves styles across line breaks", "[text][wrap]") {
    const Style red = Style{}.with_fg("#f38ba8"_rgb);
    const Style blue = Style{}.with_fg("#89b4fa"_rgb);

    Line line;
    line.push_span(Span::styled("hello ", red));
    line.push_span(Span::styled("modular world", blue));

    const auto wrapped = wrap_line(line, 8);
    REQUIRE(wrapped.size() == 3uz);
    REQUIRE(wrapped[0].spans.size() == 1uz);
    REQUIRE(wrapped[0].spans[0].content == "hello");
    REQUIRE(wrapped[0].spans[0].style == red);

    REQUIRE(wrapped[1].spans.size() == 1uz);
    REQUIRE(wrapped[1].spans[0].content == "modular");
    REQUIRE(wrapped[1].spans[0].style == blue);

    REQUIRE(wrapped[2].spans.size() == 1uz);
    REQUIRE(wrapped[2].spans[0].content == "world");
    REQUIRE(wrapped[2].spans[0].style == blue);

    SECTION("Hard-breaks words longer than max_width") {
        const Line long_word{"abcdefgh", red};
        const auto lines = wrap_line(long_word, 3);
        REQUIRE(lines.size() == 3uz);
        REQUIRE(lines[0].spans[0].content == "abc");
        REQUIRE(lines[1].spans[0].content == "def");
        REQUIRE(lines[2].spans[0].content == "gh");
    }

    SECTION("Text::from_string splits multiline strings") {
        const auto txt = Text::from_string("line1\n日本\nend");
        REQUIRE(txt.height() == 3uz);
        REQUIRE(txt.width() == 5uz);
    }
}

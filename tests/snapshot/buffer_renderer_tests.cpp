#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

TEST_CASE("Buffer handles wide glyphs, orphan cleanup, and overflow arena", "[buffer][unicode]") {
    Buffer buf{{6, 2}};
    Viewport vp{buf, Rect::from_size(buf.size())};

    SECTION("Overwriting lead or trailing cell of wide glyph cleans up its partner") {
        vp.put_text(0, 0, "日本語");
        REQUIRE(buf.to_plain_text() == "日本語\n      ");

        // Overwrite trailing half of '日' (x=1) with 'X' -> lead at x=0 becomes space
        vp.put_text(1, 0, "X");
        REQUIRE(buf.to_plain_text() == " X本語\n      ");

        // Overwrite lead half of '本' (x=2) with 'Y' -> trailing half at x=3 becomes space
        vp.put_text(2, 0, "Y");
        REQUIRE(buf.to_plain_text() == " XY 語\n      ");
    }

    SECTION("Wide glyph at rightmost edge does not overflow or corrupt") {
        vp.put_text(5, 0, "日");
        REQUIRE(buf.to_plain_text() == "      \n      ");
    }

    SECTION("Long ZWJ grapheme (>16 bytes) uses overflow arena cleanly") {
        const std::string family = "👨‍👩‍👧‍👦";
        vp.put_text(0, 0, family);
        vp.put_text(2, 0, "OK");

        REQUIRE(buf[0, 0].overflow);
        REQUIRE(buf[0, 0].width == 2);
        REQUIRE(buf[0, 1].continuation);
        REQUIRE(buf.cell_symbol(buf[0, 0]) == family);
        REQUIRE(buf.to_plain_text() == family + "OK  \n      ");
    }

    SECTION("GridSpan subgrid exposes strided 2D slice") {
        vp.put_text(0, 0, "abcdef");
        vp.put_text(0, 1, "123456");

        const auto sub = buf.grid().subgrid(Rect{2, 0, 3, 2});
        REQUIRE(sub.width() == 3);
        REQUIRE(sub.height() == 2);
        REQUIRE(buf.cell_symbol(sub[0, 0]) == "c");
        REQUIRE(buf.cell_symbol(sub[1, 2]) == "5");
    }
}

TEST_CASE("Clipped Viewport isolates panes and aligns lines", "[buffer][viewport]") {
    Buffer buf{{10, 3}};
    Viewport root{buf, Rect::from_size(buf.size())};

    Viewport left = root.subview(Rect{0, 0, 5, 3});
    Viewport right = root.subview(Rect{5, 0, 5, 3});

    // Wide glyph '日' at local x=4 of `left` must be clipped and NOT bleed into `right`
    left.put_text(0, 0, "abcd日");
    right.put_text(0, 0, "12345");

    // Negative x with a wide glyph straddling left edge (-1..0) blanks col 0 cleanly
    left.put_text(-1, 1, "日XY");

    // Alignment inside clipped viewport
    right.put_line(1, Line{"hi"}.aligned(Alignment::Center));
    right.put_line(2, Line{"ok"}.aligned(Alignment::Right));

    REQUIRE(
        buf.to_plain_text() ==
        "abcd 12345\n"
        " XY   hi  \n"
        "        ok"
    );
}

TEST_CASE("DiffRenderer emits minimal ANSI deltas and single-write synchronized frames", "[buffer][renderer]") {
    MemoryBackend backend{{10, 2}};
    DiffRenderer renderer;

    const Style accent = Style{}.with_fg("#89b4fa"_rgb).bold();

    // Frame 1: Full redraw
    {
        auto vp = renderer.begin_frame(backend.size());
        vp.put_text(0, 0, "Hello", accent);
        vp.put_text(0, 1, "World");

        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
        REQUIRE(stats->full_redraw);
        REQUIRE(stats->cells_updated == 20uz);
        REQUIRE(backend.write_count() == 1uz);

        const auto payload = backend.last_write();
        REQUIRE(payload.starts_with("\x1b[?2026h"));
        REQUIRE(payload.ends_with("\x1b[?2026l"));
        REQUIRE(payload.find("\x1b[1;38;2;137;180;250m") != std::string_view::npos);
        REQUIRE(payload.find("Hello") != std::string_view::npos);
    }

    // Frame 2: Identical contents -> 0 writes, 0 bytes!
    {
        auto vp = renderer.begin_frame(backend.size());
        vp.put_text(0, 0, "Hello", accent);
        vp.put_text(0, 1, "World");

        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
        REQUIRE_FALSE(stats->full_redraw);
        REQUIRE(stats->cells_updated == 0uz);
        REQUIRE(stats->bytes_written == 0uz);
        REQUIRE(backend.write_count() == 1uz); // No new write!
    }

    // Frame 3: Single character change -> only 1 cell updated!
    {
        auto vp = renderer.begin_frame(backend.size());
        vp.put_text(0, 0, "Hello", accent);
        vp.put_text(0, 1, "World!");

        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
        REQUIRE_FALSE(stats->full_redraw);
        REQUIRE(stats->cells_updated == 1uz);
        REQUIRE(backend.write_count() == 2uz);

        // Row 2, Col 6 (1-indexed: "\x1b[2;6H!") wrapped in DECSET 2026
        REQUIRE(backend.last_write() == "\x1b[?2026h\x1b[2;6H!\x1b[?2026l");
    }
}

TEST_CASE("DiffRenderer respects ColorSupport downgrade and error recovery", "[buffer][renderer]") {
    SECTION("ColorSupport::Ansi256 downgrades 24-bit RGB") {
        MemoryBackend backend{{4, 1}, Capabilities{.colors = ColorSupport::Ansi256, .synchronized_output = false}};
        DiffRenderer renderer;

        auto vp = renderer.begin_frame(backend.size());
        vp.put_text(0, 0, "R", Style{}.with_fg("#ff0000"_rgb));

        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
        // Pure red -> xterm 256 index 196
        REQUIRE(backend.last_write().find("38;5;196mR") != std::string_view::npos);
    }

    SECTION("ColorSupport::None omits color SGR codes") {
        MemoryBackend backend{{4, 1}, Capabilities{.colors = ColorSupport::None, .synchronized_output = false}};
        DiffRenderer renderer;

        auto vp = renderer.begin_frame(backend.size());
        vp.put_text(0, 0, "X", Style{}.with_fg("#ff0000"_rgb));

        const auto stats = renderer.end_frame(backend);
        REQUIRE(stats.has_value());
        REQUIRE(backend.last_write().find("38;") == std::string_view::npos);
    }

    SECTION("Write error preserves front buffer so retry succeeds") {
        MemoryBackend backend{{4, 1}};
        DiffRenderer renderer;

        backend.fail_next_write(Error{ErrorCode::IoError, "EPIPE", 32});
        {
            auto vp = renderer.begin_frame(backend.size());
            vp.put_text(0, 0, "ABCD");
            const auto res = renderer.end_frame(backend);
            REQUIRE_FALSE(res.has_value());
            REQUIRE(res.error().code == ErrorCode::IoError);
        }

        // Next frame still performs full redraw because previous write failed
        {
            auto vp = renderer.begin_frame(backend.size());
            vp.put_text(0, 0, "ABCD");
            const auto res = renderer.end_frame(backend);
            REQUIRE(res.has_value());
            REQUIRE(res->full_redraw);
            REQUIRE(res->cells_updated == 4uz);
            REQUIRE(renderer.front_buffer().to_plain_text() == "ABCD");
        }
    }

    SECTION("Degenerate 0x0 terminal size is a safe no-op") {
        MemoryBackend backend{{0, 0}};
        DiffRenderer renderer;
        auto vp = renderer.begin_frame(backend.size());
        vp.put_text(0, 0, "ignored");
        const auto res = renderer.end_frame(backend);
        REQUIRE(res.has_value());
        REQUIRE(res->cells_updated == 0uz);
        REQUIRE(backend.write_count() == 0uz);
    }
}

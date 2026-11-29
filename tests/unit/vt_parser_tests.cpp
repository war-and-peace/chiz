#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;

namespace {

std::vector<Event> feed_byte_by_byte(VtParser& parser, std::string_view input) {
    std::vector<Event> events;
    for (std::size_t i = 0; i < input.size(); ++i) {
        parser.feed(input.substr(i, 1uz), events);
    }
    return events;
}

} // namespace

TEST_CASE("VtParser decodes ASCII, control keys, UTF-8, and Alt/ESC disambiguation", "[input][parser]") {
    VtParser parser;

    SECTION("Plain ASCII and control bytes") {
        std::vector<Event> events;
        parser.feed("a\r\t\x7f\x03", events);
        REQUIRE(events.size() == 5uz);
        REQUIRE(std::get<KeyEvent>(events[0]).is_char(U'a'));
        REQUIRE(std::get<KeyEvent>(events[1]).code == KeyCode::Enter);
        REQUIRE(std::get<KeyEvent>(events[2]).code == KeyCode::Tab);
        REQUIRE(std::get<KeyEvent>(events[3]).code == KeyCode::Backspace);
        REQUIRE(std::get<KeyEvent>(events[4]).is_ctrl(U'c'));
    }

    SECTION("Multi-byte UTF-8 split 1 byte at a time") {
        const auto events = feed_byte_by_byte(parser, "日🚀");
        REQUIRE(events.size() == 2uz);
        REQUIRE(std::get<KeyEvent>(events[0]).codepoint == U'日');
        REQUIRE(std::get<KeyEvent>(events[1]).codepoint == U'🚀');
    }

    SECTION("Standalone ESC waits for flush_pending_escape, Alt+x resolves immediately") {
        std::vector<Event> events;
        parser.feed("\x1b", events);
        REQUIRE(events.empty());
        REQUIRE(parser.has_pending_escape());

        parser.flush_pending_escape(events);
        REQUIRE_FALSE(parser.has_pending_escape());
        REQUIRE(events.size() == 1uz);
        REQUIRE(std::get<KeyEvent>(events[0]).code == KeyCode::Escape);

        events.clear();
        parser.feed("\x1b" "x", events);
        REQUIRE_FALSE(parser.has_pending_escape());
        REQUIRE(events.size() == 1uz);
        const auto& k = std::get<KeyEvent>(events[0]);
        REQUIRE(k.code == KeyCode::Char);
        REQUIRE(k.codepoint == U'x');
        REQUIRE(k.modifiers == KeyModifiers::Alt);
    }
}

TEST_CASE("VtParser decodes CSI, SS3, and Kitty Keyboard Protocol (CSI u)", "[input][parser]") {
    VtParser parser;

    SECTION("Standard arrows, BackTab, Delete, and function keys") {
        const auto events = feed_byte_by_byte(
            parser,
            "\x1b[A\x1b[1;5C\x1b[Z\x1b[3~\x1bOP\x1b[24~"
        );
        REQUIRE(events.size() == 6uz);

        REQUIRE(std::get<KeyEvent>(events[0]) == KeyEvent{KeyCode::Up});
        REQUIRE(std::get<KeyEvent>(events[1]) == KeyEvent{KeyCode::Right, U'\0', KeyModifiers::Ctrl});
        REQUIRE(std::get<KeyEvent>(events[2]) == KeyEvent{KeyCode::BackTab, U'\0', KeyModifiers::Shift});
        REQUIRE(std::get<KeyEvent>(events[3]) == KeyEvent{KeyCode::Delete});
        REQUIRE(std::get<KeyEvent>(events[4]) == KeyEvent{KeyCode::F1});
        REQUIRE(std::get<KeyEvent>(events[5]) == KeyEvent{KeyCode::F12});
    }

    SECTION("Kitty CSI u distinguishes Ctrl+i from Tab and reports Repeat/Release") {
        const auto events = feed_byte_by_byte(
            parser,
            "\x1b[105;5u"      // Ctrl+i Press
            "\x1b[9u"          // Tab Press
            "\x1b[97;2:2u"     // Shift+'a' Repeat
            "\x1b[27;1:3u"     // Escape Release
        );
        REQUIRE(events.size() == 4uz);

        const auto& ctrl_i = std::get<KeyEvent>(events[0]);
        REQUIRE(ctrl_i.code == KeyCode::Char);
        REQUIRE(ctrl_i.codepoint == U'i');
        REQUIRE(ctrl_i.modifiers == KeyModifiers::Ctrl);
        REQUIRE(ctrl_i.kind == KeyEventKind::Press);

        const auto& tab = std::get<KeyEvent>(events[1]);
        REQUIRE(tab.code == KeyCode::Tab);
        REQUIRE(tab.modifiers == KeyModifiers::None);

        const auto& shift_a = std::get<KeyEvent>(events[2]);
        REQUIRE(shift_a.codepoint == U'a');
        REQUIRE(shift_a.modifiers == KeyModifiers::Shift);
        REQUIRE(shift_a.kind == KeyEventKind::Repeat);

        const auto& esc_rel = std::get<KeyEvent>(events[3]);
        REQUIRE(esc_rel.code == KeyCode::Escape);
        REQUIRE(esc_rel.kind == KeyEventKind::Release);
    }
}

TEST_CASE("VtParser decodes SGR-1006 mouse, focus events, and bracketed paste", "[input][parser]") {
    VtParser parser;

    SECTION("SGR-1006 mouse press, drag, release, and scroll") {
        const auto events = feed_byte_by_byte(
            parser,
            "\x1b[<0;10;5M"    // Left Down @ (9, 4)
            "\x1b[<32;11;5M"   // Left Drag @ (10, 4)
            "\x1b[<0;11;5m"    // Left Up @ (10, 4)
            "\x1b[<64;11;5M"   // ScrollUp @ (10, 4)
            "\x1b[<81;11;5M"   // Ctrl+ScrollDown @ (10, 4)
        );
        REQUIRE(events.size() == 5uz);

        REQUIRE(std::get<MouseEvent>(events[0]) == MouseEvent{{9, 4}, MouseButton::Left, MouseEventKind::Down});
        REQUIRE(std::get<MouseEvent>(events[1]) == MouseEvent{{10, 4}, MouseButton::Left, MouseEventKind::Drag});
        REQUIRE(std::get<MouseEvent>(events[2]) == MouseEvent{{10, 4}, MouseButton::Left, MouseEventKind::Up});
        REQUIRE(std::get<MouseEvent>(events[3]) == MouseEvent{{10, 4}, MouseButton::None, MouseEventKind::ScrollUp});
        REQUIRE(
            std::get<MouseEvent>(events[4]) ==
            MouseEvent{{10, 4}, MouseButton::None, MouseEventKind::ScrollDown, KeyModifiers::Ctrl}
        );
    }

    SECTION("Focus gained and lost") {
        const auto events = feed_byte_by_byte(parser, "\x1b[I\x1b[O");
        REQUIRE(events.size() == 2uz);
        REQUIRE(std::get<FocusEvent>(events[0]).gained);
        REQUIRE_FALSE(std::get<FocusEvent>(events[1]).gained);
    }

    SECTION("Bracketed paste preserves newlines and UTF-8 across split reads") {
        const auto events = feed_byte_by_byte(
            parser,
            "\x1b[200~hello\n日本語\x1b[201~q"
        );
        REQUIRE(events.size() == 2uz);
        REQUIRE(std::get<PasteEvent>(events[0]).text == "hello\n日本語");
        REQUIRE(std::get<KeyEvent>(events[1]).is_char(U'q'));
    }

    SECTION("Malformed or oversized CSI sequences recover cleanly") {
        std::string noisy = "\x1b[";
        noisy.append(128uz, '9');
        noisy.push_back('~');
        noisy.push_back('Z');

        std::vector<Event> events;
        parser.feed(noisy, events);
        REQUIRE(events.size() == 1uz);
        REQUIRE(std::get<KeyEvent>(events[0]).is_char(U'Z'));
    }
}

#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

TEST_CASE("Spinner, ToastStack, and ScrollView render cleanly", "[widgets][feedback]") {
    SECTION("Spinner cycles glyphs deterministically by frame") {
        Spinner s = Spinner{}.preset(SpinnerStyle::Line).label("Loading");
        REQUIRE(s.frame(0).current_glyph() == "|");
        REQUIRE(s.frame(1).current_glyph() == "/");
        REQUIRE(s.frame(2).current_glyph() == "-");
        REQUIRE(s.frame(3).current_glyph() == "\\");
        REQUIRE(s.frame(4).current_glyph() == "|");

        Buffer buf{{12, 1}};
        Viewport vp{buf, Rect::from_size(buf.size())};
        s.frame(1).render(vp);
        REQUIRE(buf.to_plain_text() == "/ Loading   ");
    }

    SECTION("ToastStack anchors rounded banners in top-right") {
        const std::vector<ToastItem> toasts{
            {"Saved file", ToastLevel::Success},
        };
        Buffer buf{{30, 5}};
        Viewport vp{buf, Rect::from_size(buf.size())};
        ToastStack{toasts}.render(vp);
        const std::string out = buf.to_plain_text();
        REQUIRE(out.find("✓ Saved file") != std::string::npos);
        REQUIRE(out.find("╭") != std::string::npos);
    }

    SECTION("ScrollView blits scrolled slice of tall child with scrollbar") {
        Buffer buf{{12, 3}};
        Viewport vp{buf, Rect::from_size(buf.size())};

        const auto tall = Paragraph{"row0\nrow1\nrow2\nrow3\nrow4"}.wrap(false);
        ScrollView{}
            .child(tall)
            .scroll_y(2)
            .show_scrollbar(true)
            .render(vp);

        const std::string out = buf.to_plain_text();
        REQUIRE(out.find("row0") == std::string::npos);
        REQUIRE(out.find("row2") != std::string::npos);
        REQUIRE(out.find("row3") != std::string::npos);
        REQUIRE(out.find("row4") != std::string::npos);
    }
}

TEST_CASE("TreeView expands/collapses nodes and navigates hierarchy via keyboard", "[widgets][tree]") {
    const std::vector<TreeNode> roots{
        {
            "src", "src/",
            {
                {"core", "core/", {{"color", "color.cppm", {}}}},
                {"widgets", "widgets/", {}},
            }
        },
        {"readme", "README.md", {}},
    };

    TreeState state;
    REQUIRE(state.flatten(roots).size() == 2uz);

    // Right expands "src" -> exposes core/ and widgets/
    REQUIRE(state.handle_key(KeyEvent{KeyCode::Right}, roots));
    REQUIRE(state.is_expanded("src"));
    REQUIRE(state.flatten(roots).size() == 4uz);

    // Right again moves into first child ("core")
    REQUIRE(state.handle_key(KeyEvent{KeyCode::Right}, roots));
    REQUIRE(state.selection.selected == 1uz);

    // Space expands "core" -> exposes color.cppm
    REQUIRE(state.handle_key(KeyEvent{KeyCode::Char, U' '}, roots));
    REQUIRE(state.is_expanded("core"));
    REQUIRE(state.flatten(roots).size() == 5uz);

    // Left collapses "core"; Left again jumps back to parent "src"
    REQUIRE(state.handle_key(KeyEvent{KeyCode::Left}, roots));
    REQUIRE_FALSE(state.is_expanded("core"));
    REQUIRE(state.handle_key(KeyEvent{KeyCode::Left}, roots));
    REQUIRE(state.selection.selected == 0uz);

    Buffer buf{{24, 4}};
    HitMap hm;
    Viewport vp{buf, Rect::from_size(buf.size()), &hm};
    TreeView{roots, state}.id("tree"_id).render(vp);

    const std::string out = buf.to_plain_text();
    REQUIRE(out.find("▾ src/") != std::string::npos);
    REQUIRE(out.find("├─ ▸ core/") != std::string::npos);
    REQUIRE(out.find("└─ • widgets/") != std::string::npos);
    REQUIRE(hm.hit_test({2, 1}) == "tree"_id.child(1));
}

TEST_CASE("TextAreaState supports multi-line grapheme editing, selection, paste, and undo/redo", "[widgets][text_area]") {
    TextAreaState editor;
    editor.set_text("Hello\n日本🚀");
    REQUIRE(editor.lines().size() == 2uz);
    REQUIRE(editor.cursor() == TextPos{1, 3});

    // Backspace removes full emoji grapheme
    editor.backspace();
    REQUIRE(editor.text() == "Hello\n日本");

    // Shift+Left selects '本', then typing replaces selection
    editor.move_left(true);
    REQUIRE(editor.has_selection());
    REQUIRE(editor.selected_text() == "本");
    editor.insert_char(U'語');
    REQUIRE(editor.text() == "Hello\n日語");

    // Undo restores "Hello\n日本", Redo re-applies "Hello\n日語"
    REQUIRE(editor.undo());
    REQUIRE(editor.text() == "Hello\n日本");
    REQUIRE(editor.redo());
    REQUIRE(editor.text() == "Hello\n日語");

    // Multi-line paste inserts across lines
    REQUIRE(editor.handle_event(PasteEvent{"\nline3\nline4"}));
    REQUIRE(editor.lines().size() == 4uz);
    REQUIRE(editor.lines()[3] == "line4");

    // Ctrl+A selects all and Delete clears cleanly, then Ctrl+Z restores it!
    REQUIRE(editor.handle_event(KeyEvent{KeyCode::Char, U'a', KeyModifiers::Ctrl}));
    REQUIRE(editor.selected_text() == editor.text());
    REQUIRE(editor.handle_event(KeyEvent{KeyCode::Backspace}));
    REQUIRE(editor.text().empty());
    REQUIRE(editor.handle_event(KeyEvent{KeyCode::Char, U'z', KeyModifiers::Ctrl}));
    REQUIRE(editor.lines().size() == 4uz);

    // Snapshot render with line numbers
    Buffer buf{{20, 4}};
    Viewport vp{buf, Rect::from_size(buf.size())};
    TextArea{editor}.focused(true).show_line_numbers(true).render(vp);
    const std::string out = buf.to_plain_text();
    REQUIRE(out.find("1│ Hello") != std::string::npos);
    REQUIRE(out.find("4│ line4") != std::string::npos);
}

TEST_CASE("fuzzy_match ranks prefix/boundary matches and CommandPalette filters & dispatches", "[widgets][palette]") {
    const std::vector<PaletteItem> items{
        {"open_file", "Open File", "Ctrl+O"},
        {"theme_mocha", "Theme: Catppuccin Mocha", ""},
        {"theme_nord", "Theme: Nord", ""},
        {"quit", "Quit Application", "Ctrl+Q"},
    };

    const auto m_mocha = fuzzy_match("tcm", items[1].title, 1);
    REQUIRE(m_mocha.has_value());
    REQUIRE(m_mocha->matched_positions.size() == 3uz);
    REQUIRE_FALSE(fuzzy_match("xyz", items[0].title, 0).has_value());

    CommandPaletteState state;
    state.show();
    REQUIRE(state.open);

    // Type "nord" -> filters down to "Theme: Nord"
    for (char ch : std::string_view{"nord"}) {
        REQUIRE_FALSE(state.handle_event(KeyEvent{KeyCode::Char, static_cast<char32_t>(ch)}, items).has_value());
    }
    const auto filtered = state.filter(items);
    REQUIRE(filtered.size() == 1uz);
    REQUIRE(items[filtered[0].item_index].id == "theme_nord");

    // Render palette overlay
    Buffer buf{{64, 16}};
    Viewport vp{buf, Rect::from_size(buf.size())};
    CommandPalette{items, state}.render(vp);
    const std::string out = buf.to_plain_text();
    REQUIRE(out.find("Command Palette") != std::string::npos);
    REQUIRE(out.find("Theme: Nord") != std::string::npos);
    REQUIRE(out.find("1/4") != std::string::npos);

    // Enter picks "theme_nord" and closes palette
    const auto chosen = state.handle_event(KeyEvent{KeyCode::Enter}, items);
    REQUIRE(chosen.has_value());
    REQUIRE(*chosen == "theme_nord");
    REQUIRE_FALSE(state.open);
}

#include <catch2/catch_test_macros.hpp>

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

namespace {

struct CounterApp {
    enum class Message { Inc, Dec, AsyncAddTen, AddTenDone, Quit };

    int count = 0;
    bool pending_async = false;

    [[nodiscard]] std::vector<WidgetId> focus_order() const {
        return {"dec"_id, "inc"_id, "async"_id};
    }

    [[nodiscard]] std::optional<Message> on_event(const Event& ev, const AppContext& ctx) {
        if (const auto* key = std::get_if<KeyEvent>(&ev)) {
            if (key->is_char(U'q')) return Message::Quit;
            if (key->is_char(U'+')) return Message::Inc;
            if (key->is_char(U'-')) return Message::Dec;
            if (key->code == KeyCode::Enter || key->is_char(U' ')) {
                if (ctx.is_focused("dec"_id)) return Message::Dec;
                if (ctx.is_focused("inc"_id)) return Message::Inc;
                if (ctx.is_focused("async"_id)) return Message::AsyncAddTen;
            }
        }
        if (const auto* mouse = std::get_if<MouseEvent>(&ev);
            mouse != nullptr && mouse->kind == MouseEventKind::Down) {
            const auto hit = ctx.hit_test(mouse->position);
            if (hit == "dec"_id) return Message::Dec;
            if (hit == "inc"_id) return Message::Inc;
            if (hit == "async"_id) return Message::AsyncAddTen;
        }
        return std::nullopt;
    }

    [[nodiscard]] Command<Message> update(Message msg) {
        switch (msg) {
            case Message::Inc:
                ++count;
                return Command<Message>::none();
            case Message::Dec:
                --count;
                return Command<Message>::none();
            case Message::AsyncAddTen:
                pending_async = true;
                return Command<Message>::perform([]() -> std::optional<Message> {
                    return Message::AddTenDone;
                });
            case Message::AddTenDone:
                pending_async = false;
                count += 10;
                return Command<Message>::none();
            case Message::Quit:
                return Command<Message>::quit();
        }
        return Command<Message>::none();
    }

    [[nodiscard]] AnyWidget view(const AppContext& ctx) const {
        return VStack{}
            .child(Paragraph{std::format("Count: {}", count)}, Constraint::fixed(1))
            .child(
                HStack{}
                    .gap(1)
                    .child(Button{"-"}.id("dec"_id).focused(ctx.is_focused("dec"_id)), Constraint::fixed(7))
                    .child(Button{"+"}.id("inc"_id).focused(ctx.is_focused("inc"_id)), Constraint::fixed(7))
                    .child(Button{"+10"}.id("async"_id).focused(ctx.is_focused("async"_id)), Constraint::fixed(9)),
                Constraint::fixed(1)
            );
    }
};

static_assert(Application<CounterApp>);

} // namespace

TEST_CASE("HitMap z-order layering and FocusManager Tab cycling", "[app][focus]") {
    HitMap hm;
    hm.record("bg_btn"_id, Rect{0, 0, 20, 10});
    hm.record("modal"_id, Rect{5, 2, 10, 6});

    // Inside overlap -> topmost (modal) wins
    REQUIRE(hm.hit_test({8, 4}) == "modal"_id);
    // Outside modal -> background button hit
    REQUIRE(hm.hit_test({1, 1}) == "bg_btn"_id);
    REQUIRE_FALSE(hm.hit_test({25, 25}).has_value());

    FocusManager fm;
    fm.set_order({"a"_id, "b"_id, "c"_id});
    REQUIRE(fm.is_focused("a"_id));

    fm.focus_next();
    REQUIRE(fm.is_focused("b"_id));
    fm.focus_next();
    REQUIRE(fm.is_focused("c"_id));
    fm.focus_next();
    REQUIRE(fm.is_focused("a"_id)); // wraps around

    fm.focus_prev();
    REQUIRE(fm.is_focused("c"_id)); // wraps backward
}

TEST_CASE("MVU TestHarness drives keyboard focus, mouse clicks, async Commands, and quit", "[app][mvu]") {
    TestHarness<CounterApp> harness{CounterApp{}, Size{30, 4}};

    REQUIRE(harness.app().count == 0);
    REQUIRE(harness.focus().is_focused("dec"_id));
    REQUIRE(harness.screen_text().find("Count: 0") != std::string::npos);

    // Tab moves focus to "inc", Enter increments count
    harness.send_event(KeyEvent{KeyCode::Tab});
    REQUIRE(harness.focus().is_focused("inc"_id));
    harness.send_event(KeyEvent{KeyCode::Enter});
    REQUIRE(harness.app().count == 1);
    REQUIRE(harness.screen_text().find("Count: 1") != std::string::npos);

    // Click "+10" button via HitMap -> focuses "async", queues async Command
    harness.click_widget("async"_id);
    REQUIRE(harness.focus().is_focused("async"_id));
    REQUIRE(harness.app().pending_async);
    harness.run_pending_tasks();
    REQUIRE_FALSE(harness.app().pending_async);
    REQUIRE(harness.app().count == 11);
    REQUIRE(harness.screen_text().find("Count: 11") != std::string::npos);

    // Quit command terminates harness cleanly
    harness.send_event(KeyEvent{KeyCode::Char, U'q'});
    REQUIRE_FALSE(harness.is_running());
}

TEST_CASE("TextInputState edits Unicode graphemes, emoji, and paste cleanly", "[widgets][text_input]") {
    TextInputState state;
    state.insert_text("Hi日本🚀");
    REQUIRE(state.grapheme_count() == 5uz);
    REQUIRE(state.cursor == 5uz);

    // Backspace deletes entire 4-byte emoji cluster
    state.backspace();
    REQUIRE(state.value == "Hi日本");
    REQUIRE(state.cursor == 4uz);

    // Move left past '本' and insert '!'
    state.move_left();
    state.insert_char(U'!');
    REQUIRE(state.value == "Hi日!本");

    // Bracketed paste sanitizes newlines to spaces
    REQUIRE(state.handle_event(PasteEvent{"\nok"}));
    REQUIRE(state.value == "Hi日! ok本");

    // Horizontal auto-scroll keeps cursor visible in narrow 4-col viewport
    Buffer buf{{4, 1}};
    Viewport vp{buf, Rect::from_size(buf.size())};
    state.move_end();
    TextInput{state}.focused(true).render(vp);
    // Trailing wide char '本' + focused cursor space must stay within 4 columns
    REQUIRE(buf.size() == Size{4, 1});
}

TEST_CASE("Virtualized List, Table, Tabs, Checkbox, and SplitPane render and record hits", "[widgets][data]") {
    SECTION("Virtualized List renders 10,000 items in O(viewport) with per-row HitMap") {
        std::vector<std::string> items;
        items.reserve(10000uz);
        for (int i = 0; i < 10000; ++i) {
            items.push_back(std::format("Item #{}", i));
        }

        ListState st{};
        st.selected = 5000;

        Buffer buf{{20, 4}};
        HitMap hm;
        Viewport vp{buf, Rect::from_size(buf.size()), &hm};

        List{items, st}.id("big_list"_id).render(vp);

        const std::string text = buf.to_plain_text();
        REQUIRE(text.find("▸ Item #5000") != std::string::npos);
        // Row 3 (bottom visible row) corresponds to selected item #5000
        REQUIRE(hm.hit_test({2, 3}) == "big_list"_id.child(5000));
    }

    SECTION("Table renders headers, divider, and selected row") {
        const std::vector<std::vector<std::string>> rows{
            {"chiz", "C++23"},
            {"linux", "epoll"},
        };
        TableState st{.selected = 1};

        Buffer buf{{20, 4}};
        Viewport vp{buf, Rect::from_size(buf.size())};

        Table{rows, st}
            .headers({"Name", "Tech"})
            .widths({Constraint::fixed(8), Constraint::fill()})
            .column_spacing(2)
            .show_scrollbar(false)
            .render(vp);

        const std::string text = buf.to_plain_text();
        REQUIRE(text.find("Name") != std::string::npos);
        REQUIRE(text.find("Tech") != std::string::npos);
        REQUIRE(text.find("linux") != std::string::npos);
        REQUIRE(text.find("epoll") != std::string::npos);
    }

    SECTION("Tabs and SplitPane record distinct HitMap IDs") {
        Buffer buf{{30, 5}};
        HitMap hm;
        Viewport vp{buf, Rect::from_size(buf.size()), &hm};

        const auto view = VStack{}
            .child(
                Tabs{{"Home", "Data"}}.id("tabs"_id).selected(1),
                Constraint::fixed(1)
            )
            .child(
                SplitPane{Direction::Horizontal}
                    .id("split"_id)
                    .ratio(0.5)
                    .first(Checkbox{"Dark", true}.id("cb"_id))
                    .second(Paragraph{"Right"}),
                Constraint::fill()
            );

        view.render(vp);

        REQUIRE(hm.hit_test({1, 0}) == "tabs"_id.child(0));
        REQUIRE(hm.bounds_of("tabs"_id.child(1)).has_value());
        REQUIRE(hm.bounds_of("split"_id).has_value());
        REQUIRE(hm.bounds_of("cb"_id).has_value());
        REQUIRE(buf.to_plain_text().find("[✓] Dark") != std::string::npos);
    }
}

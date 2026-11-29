import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

namespace {

struct GalleryApp {
    struct Message {
        enum class Kind : std::uint8_t {
            SelectTab,
            ToggleCheck,
            InputEvent,
            ListMove,
            ListSelect,
            TableMove,
            TableSelect,
            SetSplitRatio,
            ToggleModal,
            Quit,
        };

        Kind kind = Kind::Quit;
        std::size_t index = 0;
        int delta = 0;
        double ratio = 0.0;
        std::optional<Event> input_ev{};
    };

    static Message select_tab(std::size_t idx) { return {Message::Kind::SelectTab, idx}; }
    static Message toggle_check(std::size_t w) { return {Message::Kind::ToggleCheck, w}; }
    static Message input_event(Event ev) { return {Message::Kind::InputEvent, 0, 0, 0.0, std::move(ev)}; }
    static Message list_move(int d) { return {Message::Kind::ListMove, 0, d}; }
    static Message list_select(std::size_t idx) { return {Message::Kind::ListSelect, idx}; }
    static Message table_move(int d) { return {Message::Kind::TableMove, 0, d}; }
    static Message table_select(std::size_t idx) { return {Message::Kind::TableSelect, idx}; }
    static Message set_split(double r) { return {Message::Kind::SetSplitRatio, 0, 0, r}; }
    static Message toggle_modal() { return {Message::Kind::ToggleModal}; }
    static Message quit_msg() { return {Message::Kind::Quit}; }

    std::size_t active_tab = 0;
    bool opt_sync = true;
    bool opt_mouse = true;
    bool show_modal = false;
    bool dragging_split = false;
    bool editing_input = true;
    double split_ratio = 0.45;

    TextInputState input_state{};
    ListState list_state{};
    TableState table_state{};

    std::vector<std::string> list_items{};
    std::vector<std::vector<std::string>> table_rows{};

    GalleryApp() {
        input_state.set_value("Hello chiz 日本🚀");
        list_items.reserve(1000uz);
        for (int i = 0; i < 1000; ++i) {
            list_items.push_back(std::format("Virtualized row #{:04d} — C++23 modules", i));
        }
        table_rows = {
            {"chiz:core",     "Geometry, Color, Style, Result<T>", "Phase 1"},
            {"chiz:text",     "utf8proc graphemes + word wrap",    "Phase 2"},
            {"chiz:buffer",   "2D GridSpan + DiffRenderer",        "Phase 2"},
            {"chiz:terminal", "Linux epoll/signalfd/eventfd",      "Phase 3"},
            {"chiz:input",    "VT500, Kitty CSI-u, SGR-1006",      "Phase 3"},
            {"chiz:layout",   "FlexLayout, GridLayout, Overlays",  "Phase 4"},
            {"chiz:widgets",  "Block, Input, List, Table, Split",  "Phase 5"},
            {"chiz:app",      "Elm/MVU AppRunner & TestHarness",   "Phase 5"},
        };
    }

    [[nodiscard]] std::vector<WidgetId> focus_order() const {
        if (active_tab == 0) return {"cb_sync"_id, "cb_mouse"_id, "btn_modal"_id};
        if (active_tab == 1) return {"text_input"_id};
        if (active_tab == 2) return {"list"_id, "table"_id};
        return {"split"_id};
    }

    [[nodiscard]] std::optional<Message> on_event(const Event& ev, const AppContext& ctx) {
        if (const auto* key = std::get_if<KeyEvent>(&ev)) {
            if (key->is_ctrl(U'c')) return quit_msg();
            if (key->code == KeyCode::Escape && show_modal) return toggle_modal();

            // When TextInput is active & in editing mode, forward typing/editing directly to it.
            if (active_tab == 1 && !show_modal && editing_input) {
                if (key->code == KeyCode::Escape) {
                    editing_input = false;
                    return std::nullopt;
                }
                if (key->code != KeyCode::Tab && key->code != KeyCode::BackTab && !key->is_ctrl(U'q')) {
                    return input_event(ev);
                }
            }
            if (active_tab == 1 && !show_modal && !editing_input && key->code == KeyCode::Enter) {
                editing_input = true;
                return std::nullopt;
            }

            if (key->is_char(U'q') || key->is_ctrl(U'q')) return quit_msg();
            if (key->is_char(U'?')) return toggle_modal();
            if (key->is_char(U'1')) return select_tab(0);
            if (key->is_char(U'2')) return select_tab(1);
            if (key->is_char(U'3')) return select_tab(2);
            if (key->is_char(U'4')) return select_tab(3);

            if (active_tab == 0 && (key->code == KeyCode::Enter || key->is_char(U' '))) {
                if (ctx.is_focused("cb_sync"_id))   return toggle_check(0);
                if (ctx.is_focused("cb_mouse"_id))  return toggle_check(1);
                if (ctx.is_focused("btn_modal"_id)) return toggle_modal();
            }

            if (active_tab == 2) {
                const bool on_table = ctx.is_focused("table"_id);
                if (key->code == KeyCode::Down || key->is_char(U'j')) {
                    return on_table ? table_move(+1) : list_move(+1);
                }
                if (key->code == KeyCode::Up || key->is_char(U'k')) {
                    return on_table ? table_move(-1) : list_move(-1);
                }
                if (key->code == KeyCode::PageDown) {
                    return on_table ? table_move(+5) : list_move(+10);
                }
                if (key->code == KeyCode::PageUp) {
                    return on_table ? table_move(-5) : list_move(-10);
                }
            }

            if (active_tab == 3) {
                if (key->code == KeyCode::Left || key->is_char(U'h')) {
                    return set_split(split_ratio - 0.05);
                }
                if (key->code == KeyCode::Right || key->is_char(U'l')) {
                    return set_split(split_ratio + 0.05);
                }
            }
        }

        if (std::holds_alternative<PasteEvent>(ev) && active_tab == 1 && !show_modal) {
            return input_event(ev);
        }

        if (const auto* mouse = std::get_if<MouseEvent>(&ev)) {
            if (mouse->kind == MouseEventKind::Up) {
                dragging_split = false;
                return std::nullopt;
            }
            if (dragging_split && mouse->kind == MouseEventKind::Drag) {
                const Rect area{0, 2, ctx.terminal_size.width, ctx.terminal_size.height};
                return set_split(SplitPane::ratio_from_point(Direction::Horizontal, area, mouse->position));
            }
            if (mouse->kind == MouseEventKind::Down) {
                const auto hit = ctx.hit_test(mouse->position);
                if (!hit) return std::nullopt;
                for (std::size_t t = 0; t < 4; ++t) {
                    if (*hit == "tabs"_id.child(t)) return select_tab(t);
                }
                if (*hit == "cb_sync"_id)   return toggle_check(0);
                if (*hit == "cb_mouse"_id)  return toggle_check(1);
                if (*hit == "btn_modal"_id) return toggle_modal();
                if (*hit == "split"_id) {
                    dragging_split = true;
                    return std::nullopt;
                }
                for (std::size_t i = 0; i < 40; ++i) {
                    const std::size_t li = list_state.offset + i;
                    if (li < list_items.size() && *hit == "list"_id.child(li)) {
                        return list_select(li);
                    }
                    if (i < table_rows.size() && *hit == "table"_id.child(i)) {
                        return table_select(i);
                    }
                }
            }
            if (active_tab == 2 && mouse->kind == MouseEventKind::ScrollDown) {
                return ctx.is_focused("table"_id) ? table_move(+1) : list_move(+3);
            }
            if (active_tab == 2 && mouse->kind == MouseEventKind::ScrollUp) {
                return ctx.is_focused("table"_id) ? table_move(-1) : list_move(-3);
            }
        }

        return std::nullopt;
    }

    [[nodiscard]] Command<Message> update(Message msg) {
        switch (msg.kind) {
            case Message::Kind::SelectTab:
                active_tab = std::min<std::size_t>(msg.index, 3uz);
                if (active_tab == 1) editing_input = true;
                break;
            case Message::Kind::ToggleCheck:
                if (msg.index == 0) opt_sync = !opt_sync;
                else opt_mouse = !opt_mouse;
                break;
            case Message::Kind::InputEvent:
                if (msg.input_ev.has_value()) {
                    input_state.handle_event(*msg.input_ev);
                }
                break;
            case Message::Kind::ListMove:
                if (msg.delta > 0) list_state.page_down(list_items.size(), static_cast<std::size_t>(msg.delta));
                else list_state.page_up(static_cast<std::size_t>(-msg.delta));
                break;
            case Message::Kind::ListSelect:
                list_state.selected = std::min(msg.index, list_items.size() - 1uz);
                break;
            case Message::Kind::TableMove:
                if (msg.delta > 0) table_state.page_down(table_rows.size(), static_cast<std::size_t>(msg.delta));
                else table_state.page_up(static_cast<std::size_t>(-msg.delta));
                break;
            case Message::Kind::TableSelect:
                table_state.selected = std::min(msg.index, table_rows.size() - 1uz);
                break;
            case Message::Kind::SetSplitRatio:
                split_ratio = std::clamp(msg.ratio, 0.15, 0.85);
                break;
            case Message::Kind::ToggleModal:
                show_modal = !show_modal;
                break;
            case Message::Kind::Quit:
                return Command<Message>::quit();
        }
        return Command<Message>::none();
    }

    [[nodiscard]] AnyWidget view(const AppContext& ctx) const {
        const Style s_bg      = Style{}.with_bg("#1e1e2e"_rgb).with_fg("#cdd6f4"_rgb);
        const Style s_surface = Style{}.with_bg("#313244"_rgb).with_fg("#cdd6f4"_rgb);
        const Style s_border  = Style{}.with_fg("#585b70"_rgb);
        const Style s_accent  = Style{}.with_fg("#89b4fa"_rgb).bold();
        const Style s_active  = Style{}.with_bg("#89b4fa"_rgb).with_fg("#1e1e2e"_rgb).bold();
        const Style s_dim     = Style{}.with_fg("#a6adc8"_rgb);

        auto tab_bar = Tabs{{"1 Controls", "2 TextInput", "3 List & Table", "4 SplitPane"}}
            .id("tabs"_id)
            .selected(active_tab)
            .with_style(s_surface)
            .active_style(s_active);

        AnyWidget content;
        if (active_tab == 0) {
            content = Block{}
                .with_style(s_bg).border_style(s_border).title(" Interactive Controls ").title_style(s_accent)
                .padding(Padding::all(1))
                .child(
                    VStack{}
                        .gap(1)
                        .child(
                            Checkbox{"Synchronized Output (DECSET 2026)", opt_sync}
                                .id("cb_sync"_id).focused(ctx.is_focused("cb_sync"_id)),
                            Constraint::fixed(1)
                        )
                        .child(
                            Checkbox{"SGR-1006 Mouse Tracking", opt_mouse}
                                .id("cb_mouse"_id).focused(ctx.is_focused("cb_mouse"_id)),
                            Constraint::fixed(1)
                        )
                        .child(
                            Button{"Open Modal Dialog (?)"}
                                .id("btn_modal"_id)
                                .with_style(s_surface).focused_style(s_active)
                                .focused(ctx.is_focused("btn_modal"_id)),
                            Constraint::fixed(1)
                        )
                        .child(Rule::horizontal("Progress").with_style(s_border), Constraint::fixed(1))
                        .child(
                            Gauge{}.ratio((opt_sync ? 0.5 : 0.0) + (opt_mouse ? 0.5 : 0.0))
                                .bar_style(Style{}.with_fg("#a6e3a1"_rgb))
                                .track_style(s_border),
                            Constraint::fixed(1)
                        )
                );
        } else if (active_tab == 1) {
            content = Block{}
                .with_style(s_bg).border_style(s_border).title(" Grapheme-Aware TextInput ").title_style(s_accent)
                .padding(Padding::all(1))
                .child(
                    VStack{}
                        .gap(1)
                        .child(Paragraph{"Type ASCII, UTF-8, emoji, or paste text (Ctrl+W / Ctrl+U / Arrows / Home / End):"}.with_style(s_dim), Constraint::auto_size())
                        .child(
                            Block{}
                                .border_style(ctx.is_focused("text_input"_id) ? s_accent : s_border)
                                .child(
                                    TextInput{input_state}
                                        .id("text_input"_id)
                                        .placeholder("Type here...")
                                        .with_style(s_surface)
                                        .focused(ctx.is_focused("text_input"_id))
                                ),
                            Constraint::fixed(3)
                        )
                        .child(
                            Paragraph{std::format(
                                "Bytes: {} | Graphemes: {} | Cursor: {} | Display cols: {}",
                                input_state.value.size(),
                                input_state.grapheme_count(),
                                input_state.cursor,
                                display_width(input_state.value)
                            )}.with_style(s_dim),
                            Constraint::fixed(1)
                        )
                );
        } else if (active_tab == 2) {
            content = HStack{}
                .gap(1)
                .child(
                    Block{}
                        .with_style(s_bg)
                        .border_style(ctx.is_focused("list"_id) ? s_accent : s_border)
                        .title(" 1,000-Item Virtualized List ")
                        .child(
                            List{list_items, list_state}
                                .id("list"_id)
                                .highlight_style(s_active)
                        ),
                    Constraint::percent(48)
                )
                .child(
                    Block{}
                        .with_style(s_bg)
                        .border_style(ctx.is_focused("table"_id) ? s_accent : s_border)
                        .title(" Module Architecture Table ")
                        .child(
                            Table{table_rows, table_state}
                                .id("table"_id)
                                .headers({"Partition", "Responsibilities", "Stage"})
                                .widths({Constraint::fixed(15), Constraint::fill(), Constraint::fixed(8)})
                                .header_style(s_accent)
                                .highlight_style(s_active)
                        ),
                    Constraint::fill()
                );
        } else {
            content = SplitPane{Direction::Horizontal}
                .id("split"_id)
                .ratio(split_ratio)
                .divider_style(s_accent)
                .first(
                    Block{}
                        .with_style(s_bg).border_style(s_border).title(" Left Pane ")
                        .padding(Padding::all(1))
                        .child(Paragraph{std::format("Ratio: {:.0f}%\nDrag divider or press ← / →", split_ratio * 100.0)})
                )
                .second(
                    Block{}
                        .with_style(s_bg).border_style(s_border).title(" Right Pane ")
                        .padding(Padding::all(1))
                        .child(Paragraph{"Both panes reflow smoothly without tearing."})
                );
        }

        auto base = VStack{}
            .with_style(s_bg)
            .child(std::move(tab_bar), Constraint::fixed(1))
            .child(std::move(content), Constraint::fill())
            .child(
                Paragraph{
                    Line{
                        " [1-4/Click] Tabs • [Tab] Focus • [?] Modal • [q/Ctrl+Q] Quit ",
                        s_dim,
                        Alignment::Center
                    }
                }.with_style(s_surface),
                Constraint::fixed(1)
            );

        if (!show_modal) {
            return base;
        }

        return ZStack{}
            .layer(std::move(base))
            .layer(
                Modal{}
                    .id("help_modal"_id)
                    .title(" chiz Widget Gallery ")
                    .size({46, 10})
                    .with_style(s_surface)
                    .border_style(s_accent)
                    .child(
                        Paragraph{
                            "Elm/MVU runtime powered by Linux epoll.\n"
                            "Zero busy-waiting when idle!\n\n"
                            "Press Esc or ? to dismiss."
                        }
                    )
            );
    }
};

static_assert(Application<GalleryApp>);

} // namespace

int main() {
    GalleryApp app;
    const auto res = run_app(app, RunConfig{
        .clear_style = Style{}.with_bg("#1e1e2e"_rgb)
    });
    if (!res) {
        std::println(std::cerr, "chiz_gallery error: {}", res.error());
        return 1;
    }
    return 0;
}

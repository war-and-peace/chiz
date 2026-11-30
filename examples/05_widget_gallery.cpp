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
            EditorEvent,
            TreeKey,
            ListMove,
            ListSelect,
            TableMove,
            TableSelect,
            SetSplitRatio,
            ToggleModal,
            OpenPalette,
            PaletteEvent,
            Tick,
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
    static Message editor_event(Event ev) { return {Message::Kind::EditorEvent, 0, 0, 0.0, std::move(ev)}; }
    static Message tree_key(Event ev) { return {Message::Kind::TreeKey, 0, 0, 0.0, std::move(ev)}; }
    static Message list_move(int d) { return {Message::Kind::ListMove, 0, d}; }
    static Message list_select(std::size_t idx) { return {Message::Kind::ListSelect, idx}; }
    static Message table_move(int d) { return {Message::Kind::TableMove, 0, d}; }
    static Message table_select(std::size_t idx) { return {Message::Kind::TableSelect, idx}; }
    static Message set_split(double r) { return {Message::Kind::SetSplitRatio, 0, 0, r}; }
    static Message toggle_modal() { return {Message::Kind::ToggleModal}; }
    static Message open_palette() { return {Message::Kind::OpenPalette}; }
    static Message palette_event(Event ev) { return {Message::Kind::PaletteEvent, 0, 0, 0.0, std::move(ev)}; }
    static Message tick_msg() { return {Message::Kind::Tick}; }
    static Message quit_msg() { return {Message::Kind::Quit}; }

    Theme theme = Theme::catppuccin_mocha();
    std::size_t active_tab = 0;
    bool opt_sync = true;
    bool opt_mouse = true;
    bool show_modal = false;
    bool dragging_split = false;
    bool editing_text = true;
    double split_ratio = 0.45;
    std::size_t spinner_frame = 0;

    TextInputState input_state{};
    TextAreaState editor_state{};
    TreeState tree_state{};
    ListState list_state{};
    TableState table_state{};
    CommandPaletteState palette_state{};

    std::vector<std::string> list_items{};
    std::vector<std::vector<std::string>> table_rows{};
    std::vector<TreeNode> tree_roots{};
    std::vector<PaletteItem> palette_items{};
    std::vector<ToastItem> toasts{};
    std::size_t toast_ttl = 0;

    GalleryApp() {
        input_state.set_value("Hello chiz 日本🚀");
        editor_state.set_text(
            "// Multi-line grapheme TextArea\n"
            "import chiz;\n"
            "// Try Shift+Arrows, Ctrl+Z/Y, or Paste!\n"
            "auto greeting = \"Salom 日本🚀\";"
        );
        tree_roots = {
            {
                "src", "src/",
                {
                    {"core", "core/", {
                        {"color", "color.cppm", {}},
                        {"theme", "theme.cppm", {}},
                    }},
                    {"widgets", "widgets/", {
                        {"text_area", "text_area.cppm", {}},
                        {"tree", "tree.cppm", {}},
                        {"palette", "command_palette.cppm", {}},
                    }},
                }
            },
            {"tests", "tests/", {{"unit", "unit/", {}}, {"snap", "snapshot/", {}}}},
            {"readme", "README.md", {}},
        };
        tree_state.expand("src");
        tree_state.expand("widgets");

        list_items.reserve(1000uz);
        for (int i = 0; i < 1000; ++i) {
            list_items.push_back(std::format("Virtualized row #{:04d} — C++23 modules", i));
        }
        table_rows = {
            {"chiz:core",     "Geometry, Color, Style, Theme",    "Phase 1/6"},
            {"chiz:text",     "utf8proc graphemes + word wrap",   "Phase 2"},
            {"chiz:buffer",   "2D GridSpan + DiffRenderer",       "Phase 2"},
            {"chiz:terminal", "Linux epoll/signalfd/OSC 8 & 52",  "Phase 3/6"},
            {"chiz:input",    "VT500, Kitty CSI-u, SGR-1006",     "Phase 3"},
            {"chiz:layout",   "FlexLayout, GridLayout, Overlays", "Phase 4"},
            {"chiz:widgets",  "TextArea, TreeView, Palette, ...", "Phase 5/8"},
            {"chiz:app",      "Elm/MVU AppRunner & TestHarness",  "Phase 5"},
        };

        palette_items = {
            {"tab_controls", "Go to: Controls & Gauges",          "1"},
            {"tab_input",    "Go to: Single-Line TextInput",      "2"},
            {"tab_data",     "Go to: Virtualized List & Table",   "3"},
            {"tab_split",    "Go to: Resizable SplitPane",        "4"},
            {"tab_editor",   "Go to: Multi-line TextArea & Tree", "5"},
            {"theme_mocha",  "Theme: Catppuccin Mocha (Dark)",    ""},
            {"theme_latte",  "Theme: Catppuccin Latte (Light)",   ""},
            {"theme_nord",   "Theme: Nord",                       ""},
            {"theme_hc",     "Theme: High Contrast (ANSI 16)",    ""},
            {"toast_demo",   "Notify: Show Success Toast",        ""},
            {"toggle_help",  "Toggle Help Modal",                 "?"},
            {"quit",         "Quit Widget Gallery",               "Ctrl+Q"},
        };
    }

    void push_toast(std::string msg, ToastLevel level = ToastLevel::Info) {
        toasts.clear();
        toasts.push_back(ToastItem{std::move(msg), level});
        toast_ttl = 24;
    }

    [[nodiscard]] Subscription<Message> subscription() const {
        if (!toasts.empty() || active_tab == 0) {
            return Subscription<Message>::every(
                std::chrono::milliseconds{120},
                [](TickEvent) { return tick_msg(); }
            );
        }
        return Subscription<Message>::none();
    }

    [[nodiscard]] std::vector<WidgetId> focus_order() const {
        if (active_tab == 0) return {"cb_sync"_id, "cb_mouse"_id, "btn_modal"_id};
        if (active_tab == 1) return {"text_input"_id};
        if (active_tab == 2) return {"list"_id, "table"_id};
        if (active_tab == 3) return {"split"_id};
        return {"editor"_id, "tree"_id};
    }

    [[nodiscard]] std::optional<Message> on_event(const Event& ev, const AppContext& ctx) {
        if (palette_state.open) {
            if (const auto* key = std::get_if<KeyEvent>(&ev); key != nullptr && key->is_ctrl(U'c')) {
                return quit_msg();
            }
            return palette_event(ev);
        }

        if (const auto* key = std::get_if<KeyEvent>(&ev)) {
            if (key->is_ctrl(U'c') || key->is_ctrl(U'q')) return quit_msg();
            if (key->is_ctrl(U'p')) return open_palette();
            if (key->code == KeyCode::Escape && show_modal) return toggle_modal();

            // Tab 2 (TextInput) editing mode
            if (active_tab == 1 && !show_modal && editing_text) {
                if (key->code == KeyCode::Escape) {
                    editing_text = false;
                    return std::nullopt;
                }
                if (key->code != KeyCode::Tab && key->code != KeyCode::BackTab) {
                    return input_event(ev);
                }
            }

            // Tab 5 (TextArea) editing mode when focused on editor
            if (active_tab == 4 && !show_modal && ctx.is_focused("editor"_id) && editing_text) {
                if (key->code == KeyCode::Escape) {
                    editing_text = false;
                    return std::nullopt;
                }
                if (key->code != KeyCode::Tab && key->code != KeyCode::BackTab) {
                    return editor_event(ev);
                }
            }

            if ((active_tab == 1 || active_tab == 4) && !show_modal && !editing_text &&
                key->code == KeyCode::Enter) {
                editing_text = true;
                return std::nullopt;
            }

            if (key->is_char(U'q')) return quit_msg();
            if (key->is_char(U'?')) return toggle_modal();
            if (key->is_char(U'1')) return select_tab(0);
            if (key->is_char(U'2')) return select_tab(1);
            if (key->is_char(U'3')) return select_tab(2);
            if (key->is_char(U'4')) return select_tab(3);
            if (key->is_char(U'5')) return select_tab(4);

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
            }

            if (active_tab == 3) {
                if (key->code == KeyCode::Left || key->is_char(U'h')) return set_split(split_ratio - 0.05);
                if (key->code == KeyCode::Right || key->is_char(U'l')) return set_split(split_ratio + 0.05);
            }

            if (active_tab == 4 && ctx.is_focused("tree"_id)) {
                return tree_key(ev);
            }
        }

        if (std::holds_alternative<PasteEvent>(ev) && !show_modal) {
            if (active_tab == 1) return input_event(ev);
            if (active_tab == 4 && ctx.is_focused("editor"_id)) return editor_event(ev);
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
                for (std::size_t t = 0; t < 5; ++t) {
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
                    if (li < list_items.size() && *hit == "list"_id.child(li)) return list_select(li);
                    if (i < table_rows.size() && *hit == "table"_id.child(i)) return table_select(i);
                }
            }
        }

        return std::nullopt;
    }

    [[nodiscard]] Command<Message> update(Message msg) {
        switch (msg.kind) {
            case Message::Kind::SelectTab:
                active_tab = std::min<std::size_t>(msg.index, 4uz);
                if (active_tab == 1 || active_tab == 4) editing_text = true;
                break;
            case Message::Kind::ToggleCheck:
                if (msg.index == 0) opt_sync = !opt_sync;
                else opt_mouse = !opt_mouse;
                break;
            case Message::Kind::InputEvent:
                if (msg.input_ev) input_state.handle_event(*msg.input_ev);
                break;
            case Message::Kind::EditorEvent:
                if (msg.input_ev) editor_state.handle_event(*msg.input_ev);
                break;
            case Message::Kind::TreeKey:
                if (msg.input_ev) {
                    if (const auto* k = std::get_if<KeyEvent>(&*msg.input_ev)) {
                        tree_state.handle_key(*k, tree_roots);
                    }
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
            case Message::Kind::OpenPalette:
                palette_state.show();
                break;
            case Message::Kind::PaletteEvent:
                if (msg.input_ev) {
                    if (auto chosen = palette_state.handle_event(*msg.input_ev, palette_items)) {
                        if (*chosen == "tab_controls") { active_tab = 0; }
                        else if (*chosen == "tab_input") { active_tab = 1; editing_text = true; }
                        else if (*chosen == "tab_data") { active_tab = 2; }
                        else if (*chosen == "tab_split") { active_tab = 3; }
                        else if (*chosen == "tab_editor") { active_tab = 4; editing_text = true; }
                        else if (*chosen == "theme_mocha") { theme = Theme::catppuccin_mocha(); push_toast("Switched to Catppuccin Mocha", ToastLevel::Success); }
                        else if (*chosen == "theme_latte") { theme = Theme::catppuccin_latte(); push_toast("Switched to Catppuccin Latte", ToastLevel::Success); }
                        else if (*chosen == "theme_nord") { theme = Theme::nord(); push_toast("Switched to Nord", ToastLevel::Success); }
                        else if (*chosen == "theme_hc") { theme = Theme::high_contrast(); push_toast("Switched to High Contrast", ToastLevel::Info); }
                        else if (*chosen == "toast_demo") { push_toast("Action completed!", ToastLevel::Success); }
                        else if (*chosen == "toggle_help") { show_modal = !show_modal; }
                        else if (*chosen == "quit") { return Command<Message>::quit(); }
                    }
                }
                break;
            case Message::Kind::Tick:
                ++spinner_frame;
                if (toast_ttl > 0uz) {
                    --toast_ttl;
                    if (toast_ttl == 0uz) {
                        toasts.clear();
                    }
                }
                break;
            case Message::Kind::Quit:
                return Command<Message>::quit();
        }
        return Command<Message>::none();
    }

    [[nodiscard]] AnyWidget view(const AppContext& ctx) const {
        const Style s_bg      = theme.style(ThemeToken::Background);
        const Style s_surface = theme.style(ThemeToken::Surface);
        const Style s_border  = theme.style(ThemeToken::Border);
        const Style s_accent  = theme.style(ThemeToken::Accent);
        const Style s_active  = theme.style(ThemeToken::Selection);
        const Style s_dim     = theme.style(ThemeToken::TextMuted);

        auto tab_bar = Tabs{{"1 Controls", "2 Input", "3 Data", "4 Split", "5 Editor & Tree"}}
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
                        .child(Rule::horizontal("Live Status").with_style(s_border), Constraint::fixed(1))
                        .child(
                            Spinner{}.frame(spinner_frame).label("epoll event loop active").with_style(s_accent),
                            Constraint::fixed(1)
                        )
                        .child(
                            Gauge{}.ratio((opt_sync ? 0.5 : 0.0) + (opt_mouse ? 0.5 : 0.0))
                                .bar_style(theme.style(ThemeToken::Success))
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
                        .child(Paragraph{"Type ASCII/UTF-8/emoji or paste (Esc exits edit mode; Ctrl+P opens palette):"}.with_style(s_dim), Constraint::auto_size())
                        .child(
                            Block{}
                                .border_style(editing_text ? s_accent : s_border)
                                .child(
                                    TextInput{input_state}
                                        .id("text_input"_id)
                                        .placeholder("Type here...")
                                        .with_style(s_surface)
                                        .focused(editing_text)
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
                        .child(List{list_items, list_state}.id("list"_id).highlight_style(s_active)),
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
                                .widths({Constraint::fixed(15), Constraint::fill(), Constraint::fixed(9)})
                                .header_style(s_accent)
                                .highlight_style(s_active)
                        ),
                    Constraint::fill()
                );
        } else if (active_tab == 3) {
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
        } else {
            content = HStack{}
                .gap(1)
                .child(
                    Block{}
                        .with_style(s_bg)
                        .border_style(ctx.is_focused("editor"_id) ? s_accent : s_border)
                        .title(" Multi-Line TextArea (Ctrl+Z/Y, Shift+Arrows) ")
                        .child(
                            TextArea{editor_state}
                                .id("editor"_id)
                                .with_style(s_bg)
                                .focused(ctx.is_focused("editor"_id) && editing_text)
                        ),
                    Constraint::percent(62)
                )
                .child(
                    Block{}
                        .with_style(s_bg)
                        .border_style(ctx.is_focused("tree"_id) ? s_accent : s_border)
                        .title(" Project TreeView ")
                        .child(
                            TreeView{tree_roots, tree_state}
                                .id("tree"_id)
                                .with_style(s_bg)
                                .highlight_style(s_active)
                        ),
                    Constraint::fill()
                );
        }

        auto base = VStack{}
            .with_style(s_bg)
            .child(std::move(tab_bar), Constraint::fixed(1))
            .child(std::move(content), Constraint::fill())
            .child(
                Paragraph{
                    Line{
                        std::format(
                            " [1-5] Tabs • [Ctrl+P] Palette • [Tab] Focus • [Theme: {}] • [q/Ctrl+Q] Quit ",
                            theme.name()
                        ),
                        s_dim,
                        Alignment::Center
                    }
                }.with_style(s_surface),
                Constraint::fixed(1)
            );

        ZStack stack;
        (void)stack.layer(std::move(base));

        if (!toasts.empty()) {
            (void)stack.layer(ToastStack{toasts}.with_style(s_surface));
        }

        if (show_modal) {
            (void)stack.layer(
                Modal{}
                    .id("help_modal"_id)
                    .title(" chiz Widget Gallery ")
                    .size({48, 10})
                    .with_style(s_surface)
                    .border_style(s_accent)
                    .child(
                        Paragraph{
                            "Elm/MVU runtime powered by Linux epoll.\n"
                            "Press Ctrl+P anytime for the fuzzy CommandPalette!\n\n"
                            "Press Esc or ? to dismiss."
                        }
                    )
            );
        }

        if (palette_state.open) {
            (void)stack.layer(
                CommandPalette{palette_items, palette_state}
                    .id("palette"_id)
                    .with_style(s_surface)
                    .border_style(s_accent)
                    .highlight_style(s_active)
            );
        }

        return stack;
    }
};

static_assert(Application<GalleryApp>);

} // namespace

int main() {
    GalleryApp app;
    const auto res = run_app(app, RunConfig{
        .clear_style = Theme::catppuccin_mocha().style(ThemeToken::Background)
    });
    if (!res) {
        std::println(std::cerr, "chiz_gallery error: {}", res.error());
        return 1;
    }
    return 0;
}

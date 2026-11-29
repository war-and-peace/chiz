import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

namespace {

struct CounterModel {
    enum class Message { Dec, Inc, AsyncBoost, BoostDone, Quit };

    int count = 0;
    bool loading = false;

    [[nodiscard]] std::vector<WidgetId> focus_order() const {
        return {"dec"_id, "inc"_id, "boost"_id, "quit"_id};
    }

    [[nodiscard]] std::optional<Message> on_event(const Event& ev, const AppContext& ctx) {
        if (const auto* key = std::get_if<KeyEvent>(&ev)) {
            if (key->is_char(U'q') || key->is_ctrl(U'c')) return Message::Quit;
            if (key->is_char(U'+') || key->is_char(U'k') || key->code == KeyCode::Up) return Message::Inc;
            if (key->is_char(U'-') || key->is_char(U'j') || key->code == KeyCode::Down) return Message::Dec;
            if (key->code == KeyCode::Enter || key->is_char(U' ')) {
                if (ctx.is_focused("dec"_id))   return Message::Dec;
                if (ctx.is_focused("inc"_id))   return Message::Inc;
                if (ctx.is_focused("boost"_id)) return Message::AsyncBoost;
                if (ctx.is_focused("quit"_id))  return Message::Quit;
            }
        }
        if (const auto* mouse = std::get_if<MouseEvent>(&ev);
            mouse != nullptr && mouse->kind == MouseEventKind::Down) {
            const auto hit = ctx.hit_test(mouse->position);
            if (hit == "dec"_id)   return Message::Dec;
            if (hit == "inc"_id)   return Message::Inc;
            if (hit == "boost"_id) return Message::AsyncBoost;
            if (hit == "quit"_id)  return Message::Quit;
        }
        return std::nullopt;
    }

    [[nodiscard]] Command<Message> update(Message msg) {
        switch (msg) {
            case Message::Dec:
                --count;
                return Command<Message>::none();
            case Message::Inc:
                ++count;
                return Command<Message>::none();
            case Message::AsyncBoost:
                if (loading) return Command<Message>::none();
                loading = true;
                return Command<Message>::perform([]() -> std::optional<Message> {
                    std::this_thread::sleep_for(std::chrono::milliseconds{250});
                    return Message::BoostDone;
                });
            case Message::BoostDone:
                loading = false;
                count += 10;
                return Command<Message>::none();
            case Message::Quit:
                return Command<Message>::quit();
        }
        return Command<Message>::none();
    }

    [[nodiscard]] AnyWidget view(const AppContext& ctx) const {
        const Style s_bg      = Style{}.with_bg("#1e1e2e"_rgb).with_fg("#cdd6f4"_rgb);
        const Style s_accent  = Style{}.with_fg("#89b4fa"_rgb).bold();
        const Style s_focused = Style{}.with_bg("#89b4fa"_rgb).with_fg("#1e1e2e"_rgb).bold();
        const Style s_btn     = Style{}.with_bg("#313244"_rgb).with_fg("#cdd6f4"_rgb);
        const Style s_dim     = Style{}.with_fg("#a6adc8"_rgb);

        auto card = Block{}
            .with_style(s_bg)
            .border_style(s_accent)
            .title(" chiz Elm/MVU Counter ", Alignment::Center)
            .padding(Padding::all(1))
            .child(
                VStack{}
                    .gap(1)
                    .child(
                        Paragraph{
                            Line{
                                loading
                                    ? std::format("Value: {}  (async +10 running...)", count)
                                    : std::format("Value: {}", count),
                                s_accent,
                                Alignment::Center
                            }
                        },
                        Constraint::fixed(1)
                    )
                    .child(
                        HStack{}
                            .gap(1)
                            .justify(Justify::Center)
                            .child(
                                Button{"-1"}.id("dec"_id)
                                    .with_style(s_btn).focused_style(s_focused)
                                    .focused(ctx.is_focused("dec"_id)),
                                Constraint::fixed(8)
                            )
                            .child(
                                Button{"+1"}.id("inc"_id)
                                    .with_style(s_btn).focused_style(s_focused)
                                    .focused(ctx.is_focused("inc"_id)),
                                Constraint::fixed(8)
                            )
                            .child(
                                Button{"Async +10"}.id("boost"_id)
                                    .with_style(s_btn).focused_style(s_focused)
                                    .focused(ctx.is_focused("boost"_id)),
                                Constraint::fixed(15)
                            )
                            .child(
                                Button{"Quit"}.id("quit"_id)
                                    .with_style(s_btn).focused_style(s_focused)
                                    .focused(ctx.is_focused("quit"_id)),
                                Constraint::fixed(10)
                            ),
                        Constraint::fixed(1)
                    )
                    .child(
                        Paragraph{
                            Line{"Tab/Shift+Tab to focus • Enter/Click to activate • 0% idle CPU", s_dim, Alignment::Center}
                        },
                        Constraint::fixed(1)
                    )
            );

        return ZStack{}
            .layer(Spacer{}.with_style(s_bg))
            .centered(std::move(card), Size{64, 9});
    }
};

static_assert(Application<CounterModel>);

} // namespace

int main() {
    CounterModel app;
    const auto res = run_app(app, RunConfig{
        .clear_style = Style{}.with_bg("#1e1e2e"_rgb)
    });
    if (!res) {
        std::println(std::cerr, "chiz_counter error: {}", res.error());
        return 1;
    }
    return 0;
}

import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

int main() {
    auto term_res = LinuxBackend::open(TerminalConfig{});
    if (!term_res) {
        std::println(std::cerr, "Failed to open Linux terminal: {}", term_res.error());
        return 1;
    }

    LinuxBackend& term = *term_res;
    (void)term.set_tick_interval(std::chrono::milliseconds{100});

    DiffRenderer renderer;
    VtParser parser;
    std::vector<Event> events;

    bool running = true;
    bool show_help = false;
    std::uint64_t ticks = 0;
    RenderStats last_stats{};

    // Catppuccin Mocha palette
    const Style s_bg      = Style{}.with_bg("#1e1e2e"_rgb).with_fg("#cdd6f4"_rgb);
    const Style s_header  = Style{}.with_bg("#89b4fa"_rgb).with_fg("#1e1e2e"_rgb).bold();
    const Style s_border  = Style{}.with_fg("#585b70"_rgb);
    const Style s_accent  = Style{}.with_fg("#89b4fa"_rgb).bold();
    const Style s_green   = Style{}.with_fg("#a6e3a1"_rgb);
    const Style s_peach   = Style{}.with_fg("#fab387"_rgb);
    const Style s_mauve   = Style{}.with_fg("#cba6f7"_rgb);
    const Style s_track   = Style{}.with_fg("#45475a"_rgb);
    const Style s_dim     = Style{}.with_fg("#a6adc8"_rgb);

    auto build_view = [&](Size sz) -> AnyWidget {
        const double phase = static_cast<double>(ticks) * 0.18;
        const double cpu = 0.50 + 0.35 * std::sin(phase);
        const double mem = 0.62 + 0.15 * std::cos(phase * 0.6);
        const double net = 0.30 + 0.25 * std::sin(phase * 1.4 + 1.0);

        auto header = Paragraph{
            Line{
                std::format(" chiz Responsive Dashboard — {}  [?] Help  [q] Quit ", sz),
                s_header,
                Alignment::Center
            }
        }.with_style(s_header);

        auto metrics_block = Block{}
            .with_style(s_bg)
            .border_style(s_border)
            .title(" System Telemetry ")
            .title_style(s_accent)
            .padding(Padding::symmetric(0, 1))
            .child(
                VStack{}
                    .gap(1)
                    .child(Paragraph{"CPU Load"}.with_style(s_dim), Constraint::fixed(1))
                    .child(Gauge{}.ratio(cpu).bar_style(s_green).track_style(s_track), Constraint::fixed(1))
                    .child(Paragraph{"Memory"}.with_style(s_dim), Constraint::fixed(1))
                    .child(Gauge{}.ratio(mem).bar_style(s_peach).track_style(s_track), Constraint::fixed(1))
                    .child(Paragraph{"Network I/O"}.with_style(s_dim), Constraint::fixed(1))
                    .child(Gauge{}.ratio(net).bar_style(s_mauve).track_style(s_track), Constraint::fixed(1))
            );

        auto notes_block = Block{}
            .with_style(s_bg)
            .border_style(s_border)
            .title(" Layout Notes ")
            .title_style(s_accent)
            .padding(Padding::symmetric(0, 1))
            .child(
                VStack{}
                    .gap(1)
                    .child(
                        Paragraph{
                            "Resize your terminal freely — chiz reflows nested Flex/Grid "
                            "constraints, word-wrapped paragraphs, and 1/8th-block gauges "
                            "with zero tearing via DECSET 2026."
                        }.wrap(true),
                        Constraint::auto_size()
                    )
                    .child(Rule::horizontal("Frame Stats").with_style(s_border), Constraint::fixed(1))
                    .child(
                        Paragraph{std::format(
                            "Tick: {}\nCells updated: {}\nBytes emitted: {}",
                            ticks,
                            last_stats.cells_updated,
                            last_stats.bytes_written
                        )}.with_style(s_dim),
                        Constraint::fill()
                    )
            );

        // Responsive breakpoint: stack vertically on narrow terminals (< 64 cols)
        AnyWidget body = (sz.width >= 64)
            ? AnyWidget{
                HStack{}
                    .gap(1)
                    .child(std::move(metrics_block), Constraint::percent(45))
                    .child(std::move(notes_block), Constraint::fill())
            }
            : AnyWidget{
                VStack{}
                    .gap(1)
                    .child(std::move(metrics_block), Constraint::fill(1))
                    .child(std::move(notes_block), Constraint::fill(1))
            };

        auto base = VStack{}
            .with_style(s_bg)
            .child(std::move(header), Constraint::fixed(1))
            .child(std::move(body), Constraint::fill())
            .child(
                Paragraph{
                    Line{" Built with C++23 Modules + import std; ", s_dim, Alignment::Right}
                },
                Constraint::fixed(1)
            );

        if (!show_help) {
            return base;
        }

        auto modal = Block{}
            .with_style(Style{}.with_bg("#313244"_rgb).with_fg("#cdd6f4"_rgb))
            .border_set(BorderSet::Double)
            .border_style(s_accent)
            .title(" Help ", Alignment::Center)
            .padding(Padding::all(1))
            .child(
                Paragraph{
                    "Keybindings:\n"
                    "  ? / Esc  Toggle this modal\n"
                    "  Ctrl+L   Force full redraw\n"
                    "  q / ^C   Quit cleanly"
                }
            );

        return ZStack{}
            .layer(std::move(base))
            .centered(std::move(modal), Size{36, 9});
    };

    auto draw = [&]() -> Result<void> {
        const Size sz = term.size();
        auto vp = renderer.begin_frame(sz, s_bg);
        build_view(sz).render(vp);
        auto stats = renderer.end_frame(term);
        if (!stats) {
            return std::unexpected{std::move(stats.error())};
        }
        last_stats = *stats;
        return {};
    };

    if (auto r = draw(); !r) {
        return 1;
    }

    while (running) {
        events.clear();
        auto poll_res = term.poll_events(parser, events);
        if (!poll_res || poll_res->interrupted) {
            break;
        }

        bool dirty = false;
        for (const auto& ev : events) {
            if (const auto* key = std::get_if<KeyEvent>(&ev)) {
                if (key->is_char(U'q') || key->is_ctrl(U'c')) {
                    running = false;
                    break;
                }
                if (key->is_char(U'?')) {
                    show_help = !show_help;
                    dirty = true;
                } else if (key->code == KeyCode::Escape && show_help) {
                    show_help = false;
                    dirty = true;
                } else if (key->is_ctrl(U'l')) {
                    renderer.invalidate();
                    dirty = true;
                }
            } else if (std::holds_alternative<ResizeEvent>(ev)) {
                dirty = true;
            } else if (const auto* tick = std::get_if<TickEvent>(&ev)) {
                ticks += tick->count;
                dirty = true;
            }
        }

        if (running && dirty) {
            if (auto r = draw(); !r) {
                break;
            }
        }
    }

    return 0;
}

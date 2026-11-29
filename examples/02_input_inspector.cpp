import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

namespace {

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

std::string describe_event(const Event& ev) {
    return std::visit(Overloaded{
        [](const KeyEvent& k) { return std::format("Key:    {}", k); },
        [](const MouseEvent& m) { return std::format("Mouse:  {}", m); },
        [](const ResizeEvent& r) { return std::format("Resize: {}", r.size); },
        [](const PasteEvent& p) { return std::format("Paste:  {} bytes", p.text.size()); },
        [](const FocusEvent& f) { return std::format("Focus:  {}", f.gained ? "Gained" : "Lost"); },
        [](const TickEvent& t) { return std::format("Tick:   +{}", t.count); },
    }, ev);
}

} // namespace

int main() {
    auto term_res = LinuxBackend::open(TerminalConfig{});
    if (!term_res) {
        std::println(std::cerr, "Failed to open Linux terminal: {}", term_res.error());
        return 1;
    }

    LinuxBackend& term = *term_res;
    DiffRenderer renderer;
    VtParser parser;

    std::deque<std::string> log_lines;
    std::vector<Event> events;
    RenderStats last_stats{};
    bool running = true;

    const Style header_style = Style{}.with_fg("#1e1e2e"_rgb).with_bg("#89b4fa"_rgb).bold();
    const Style hint_style   = Style{}.with_fg("#a6adc8"_rgb);
    const Style item_style   = Style{}.with_fg("#cdd6f4"_rgb);
    const Style bg_style     = Style{}.with_bg("#1e1e2e"_rgb);

    auto draw = [&]() -> Result<void> {
        const Size sz = term.size();
        auto vp = renderer.begin_frame(sz, bg_style);

        // Header bar
        if (sz.height >= 1) {
            auto bar = vp.subview(Rect{0, 0, sz.width, 1});
            bar.fill(header_style);
            bar.put_line(
                0,
                Line{std::format(" chiz Input Inspector — {}  (q / Ctrl+C to quit) ", sz), header_style}
            );
        }

        // Subtitle / frame telemetry
        if (sz.height >= 2) {
            vp.put_text(
                1,
                1,
                std::format(
                    "Last frame: {} cells, {} bytes | Type keys, click/scroll, paste, or resize",
                    last_stats.cells_updated,
                    last_stats.bytes_written
                ),
                hint_style
            );
        }

        // Event log
        if (sz.height >= 4) {
            const auto max_rows = static_cast<std::size_t>(sz.height - 3);
            while (log_lines.size() > max_rows) {
                log_lines.pop_front();
            }
            for (const auto& [idx, line] : log_lines | std::views::enumerate) {
                vp.put_text(
                    2,
                    static_cast<std::int16_t>(3 + idx),
                    line,
                    item_style
                );
            }
        }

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
        if (!poll_res) {
            break;
        }
        if (poll_res->interrupted) {
            break;
        }

        for (const auto& ev : events) {
            if (const auto* key = std::get_if<KeyEvent>(&ev)) {
                if (key->is_char(U'q') || key->is_ctrl(U'c')) {
                    running = false;
                    break;
                }
                if (key->is_ctrl(U'l')) {
                    renderer.invalidate();
                }
            }
            log_lines.push_back(describe_event(ev));
        }

        if (running && !events.empty()) {
            if (auto r = draw(); !r) {
                break;
            }
        }
    }

    return 0;
}

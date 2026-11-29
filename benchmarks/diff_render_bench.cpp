import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

namespace {

using Clock = std::chrono::steady_clock;

/// Zero-copy sink backend for measuring pure renderer & diff throughput.
struct NullBackend {
    Size sz{200, 60};
    Capabilities caps{};
    std::size_t total_bytes = 0;

    [[nodiscard]] Size size() const noexcept { return sz; }
    [[nodiscard]] Capabilities capabilities() const noexcept { return caps; }
    [[nodiscard]] Result<void> write_all(std::string_view data) noexcept {
        total_bytes += data.size();
        return {};
    }
};

static_assert(TerminalBackend<NullBackend>);

template <typename Fn>
double measure_us(std::size_t warmup, std::size_t iters, Fn&& fn) {
    for (std::size_t i = 0; i < warmup; ++i) {
        fn(i);
    }
    const auto t0 = Clock::now();
    for (std::size_t i = 0; i < iters; ++i) {
        fn(i);
    }
    const auto elapsed_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        Clock::now() - t0
    ).count();
    return static_cast<double>(elapsed_ns) / static_cast<double>(iters) / 1000.0;
}

} // namespace

int main() {
    constexpr Size kScreen{200, 60}; // 12,000 cells
    const Theme theme = Theme::catppuccin_mocha();
    const Style bg = theme.style(ThemeToken::Background);
    const Style text_s = theme.style(ThemeToken::Text);
    const Style accent_s = theme.style(ThemeToken::Accent);
    const Style muted_s = theme.style(ThemeToken::TextMuted);

    NullBackend sink{.sz = kScreen};
    DiffRenderer renderer;

    // 1. Full redraw of 200x60 (12,000 styled cells)
    const double full_us = measure_us(10, 200, [&](std::size_t iter) {
        renderer.invalidate();
        auto vp = renderer.begin_frame(kScreen, bg);
        for (std::uint16_t y = 0; y < kScreen.height; ++y) {
            const Style s = (y % 4 == 0) ? accent_s : text_s;
            vp.put_text(0, static_cast<std::int16_t>(y),
                "chiz C++23 modular TUI benchmark row — 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ "
                "synchronized output DECSET 2026 zero-tearing diff engine",
                s);
            if (y == 0) {
                vp.put_cell(199, 0, Grapheme{(iter & 1uz) ? "A" : "B", 1}, accent_s);
            }
        }
        (void)renderer.end_frame(sink);
    });

    // Establish baseline frame for partial / single-cell / no-op benchmarks
    auto draw_baseline = [&](Viewport& vp) {
        for (std::uint16_t y = 0; y < kScreen.height; ++y) {
            vp.put_text(0, static_cast<std::int16_t>(y),
                "chiz C++23 modular TUI benchmark row — 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ "
                "synchronized output DECSET 2026 zero-tearing diff engine",
                (y % 4 == 0) ? accent_s : text_s);
        }
    };

    {
        auto vp = renderer.begin_frame(kScreen, bg);
        draw_baseline(vp);
        (void)renderer.end_frame(sink);
    }

    // 2. Partial diff: 3 rows changed (~5% = 600 cells)
    const double partial_us = measure_us(20, 500, [&](std::size_t iter) {
        auto vp = renderer.begin_frame(kScreen, bg);
        draw_baseline(vp);
        const std::string line = std::format("Updated live telemetry tick {:08d}  CPU: 42.7%  MEM: 61.3%", iter);
        vp.put_text(0, 10, line, accent_s);
        vp.put_text(0, 20, line, muted_s);
        vp.put_text(0, 30, line, accent_s);
        (void)renderer.end_frame(sink);
    });

    // 3. No-op identical frame diff (pure diff pass, 0 bytes emitted)
    {
        auto vp = renderer.begin_frame(kScreen, bg);
        draw_baseline(vp);
        (void)renderer.end_frame(sink);
    }
    const double noop_us = measure_us(20, 1000, [&](std::size_t) {
        auto vp = renderer.begin_frame(kScreen, bg);
        draw_baseline(vp);
        (void)renderer.end_frame(sink);
    });

    // 4. 100,000-item virtualized List render on 200x60
    std::vector<std::string> big_list;
    big_list.reserve(100000uz);
    for (int i = 0; i < 100000; ++i) {
        big_list.push_back(std::format("Log entry #{:06d} [INFO] epoll wakeup handled cleanly", i));
    }
    ListState list_state{.selected = 50000};
    const double list_us = measure_us(20, 500, [&](std::size_t iter) {
        list_state.selected = 50000uz + (iter % 100uz);
        auto vp = renderer.begin_frame(kScreen, bg);
        List{big_list, list_state}
            .with_style(text_s)
            .highlight_style(theme.style(ThemeToken::Selection))
            .render(vp);
        (void)renderer.end_frame(sink);
    });

    // 5. VtParser throughput on 2 MB mixed valid + CSI + SGR mouse + UTF-8 stream
    std::string input_stream;
    constexpr std::string_view kSample = "hello\x1b[1;5C\x1b[<0;42;17M\x1b[105;5:1u日本語";
    input_stream.reserve(2uz * 1024uz * 1024uz);
    while (input_stream.size() < 2uz * 1024uz * 1024uz) {
        input_stream.append(kSample);
    }
    VtParser parser;
    std::vector<Event> events;
    events.reserve(256000uz);
    const auto pt0 = Clock::now();
    parser.feed(input_stream, events);
    const double parse_ms = std::chrono::duration<double, std::milli>(Clock::now() - pt0).count();
    const double parse_mb_s = (static_cast<double>(input_stream.size()) / (1024.0 * 1024.0))
        / (parse_ms / 1000.0);

    std::println("chiz Benchmarks (200x60 = 12,000 cells)");
    std::println("----------------------------------------------------------");
    std::println("  Full frame redraw + ANSI emit: {:8.1f} us ({:.3f} ms)", full_us, full_us / 1000.0);
    std::println("  Partial diff (3 rows changed): {:8.1f} us ({:.3f} ms)", partial_us, partial_us / 1000.0);
    std::println("  Identical frame (no-op diff):  {:8.1f} us ({:.3f} ms)", noop_us, noop_us / 1000.0);
    std::println("  100k-item virtualized List:    {:8.1f} us ({:.3f} ms)", list_us, list_us / 1000.0);
    std::println("  VtParser (2 MiB mixed stream): {:8.2f} ms ({:.1f} MiB/s, {} events)", parse_ms, parse_mb_s, events.size());
    std::println("  Total sink bytes written:      {}", sink.total_bytes);

    return 0;
}

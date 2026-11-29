import std;
import chiz;

using namespace chiz::literals;

struct DummyWidget : chiz::StyledMixin {
    std::string label{};
};

int main() {
    constexpr auto accent = "#89b4fa"_rgb;
    constexpr auto surface = "#1e1e2e"_rgb;

    const auto screen = chiz::Rect::from_size({80, 24});
    const auto [sidebar, main_area] = screen.split_horizontal(24);
    const auto inner = main_area.inset(chiz::Padding::all(1));

    const auto widget = DummyWidget{{}, "Hello chiz!"}
        .fg(accent)
        .bg(surface)
        .bold();

    std::println("chiz C++23 module smoke test");
    std::println("  screen:    {}", screen);
    std::println("  sidebar:   {}", sidebar);
    std::println("  main_area: {}", inner);
    std::println("  widget:    '{}' with {}", widget.label, widget.style);

    chiz::Result<int> ok = 42;
    chiz::Result<int> err = chiz::make_error(chiz::ErrorCode::TerminalNotTty, "stdout is not a tty");
    std::println("  ok={} err={}", *ok, err.error());

    return 0;
}

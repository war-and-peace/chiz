import std;
import chiz;

using namespace chiz;
using namespace chiz::literals;

int main() {
    const Theme theme = Theme::catppuccin_mocha();
    MemoryBackend backend{{28, 3}};
    DiffRenderer renderer;

    auto vp = renderer.begin_frame(backend.size(), theme.style(ThemeToken::Background));
    Block{}
        .title(" find_package(chiz) ")
        .border_style(theme.style(ThemeToken::Accent))
        .child(Paragraph{"Unicode 日本🚀 OK"}.with_style(theme.style(ThemeToken::Text)))
        .render(vp);

    const auto stats = renderer.end_frame(backend);
    if (!stats) {
        std::println(std::cerr, "render failed: {}", stats.error());
        return 1;
    }

    const std::string text = renderer.front_buffer().to_plain_text();
    if (text.find("Unicode 日本🚀 OK") == std::string::npos) {
        std::println(std::cerr, "unexpected rendered output:\n{}", text);
        return 1;
    }

    std::println(
        "chiz packaging consumer OK: {} cells, {} bytes",
        stats->cells_updated,
        stats->bytes_written
    );
    return 0;
}

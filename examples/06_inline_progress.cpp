import std;
import chiz;

namespace {

using namespace std::chrono_literals;

struct BuildTask {
    std::string name;
    std::uint8_t target_ticks;
};

struct InlineProgressApp {
    enum class Msg : std::uint8_t {
        Tick,
        Quit,
    };
    using Message = Msg;

    std::vector<BuildTask> tasks{
        {"Scanning C++23 module dependencies", 8},
        {"Compiling chiz partitions", 12},
        {"Linking & verifying inline output", 8},
    };
    std::size_t current_task = 0;
    std::uint8_t task_ticks = 0;
    std::size_t spinner_frame = 0;
    bool finished = false;

    [[nodiscard]] chiz::Subscription<Message> subscription() const {
        if (finished) {
            return chiz::Subscription<Message>::none();
        }
        return chiz::Subscription<Message>::every(60ms, [](chiz::TickEvent) { return Msg::Tick; });
    }

    [[nodiscard]] std::optional<Message> on_event(const chiz::Event& ev, const chiz::AppContext&) {
        if (const auto* ke = std::get_if<chiz::KeyEvent>(&ev)) {
            if (ke->is_char(U'q') || ke->is_ctrl(U'c')) {
                return Msg::Quit;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] chiz::Command<Message> update(Message msg) {
        switch (msg) {
            case Msg::Quit:
                return chiz::Command<Message>::quit();
            case Msg::Tick:
                ++spinner_frame;
                if (!finished && current_task < tasks.size()) {
                    ++task_ticks;
                    if (task_ticks >= tasks[current_task].target_ticks) {
                        task_ticks = 0;
                        ++current_task;
                        if (current_task >= tasks.size()) {
                            finished = true;
                        }
                    }
                }
                return chiz::Command<Message>::none();
        }
        return chiz::Command<Message>::none();
    }

    [[nodiscard]] double overall_progress() const noexcept {
        std::size_t total = 0;
        std::size_t done = 0;
        for (std::size_t i = 0; i < tasks.size(); ++i) {
            total += tasks[i].target_ticks;
            if (i < current_task) {
                done += tasks[i].target_ticks;
            } else if (i == current_task) {
                done += task_ticks;
            }
        }
        return total == 0 ? 1.0 : static_cast<double>(done) / static_cast<double>(total);
    }

    [[nodiscard]] chiz::AnyWidget view(const chiz::AppContext& ctx) const {
        const auto theme = ctx.adaptive_theme();

        const std::string header_text = std::format(
            "chiz inline runner  [theme: {}]  (press q to exit)",
            theme.name()
        );

        chiz::VStack rows;
        (void)rows.child(
            chiz::Paragraph{header_text}.with_style(theme.style(chiz::ThemeToken::Accent).bold()),
            chiz::Constraint::fixed(1)
        );

        for (std::size_t i = 0; i < tasks.size(); ++i) {
            if (i < current_task) {
                (void)rows.child(
                    chiz::Paragraph{std::format("  ✓ {}", tasks[i].name)}
                        .with_style(theme.style(chiz::ThemeToken::Success)),
                    chiz::Constraint::fixed(1)
                );
            } else if (i == current_task && !finished) {
                (void)rows.child(
                    chiz::Spinner{}
                        .preset(chiz::SpinnerStyle::BrailleDots)
                        .frame(spinner_frame)
                        .label(std::format(" {}", tasks[i].name))
                        .with_style(theme.style(chiz::ThemeToken::Text)),
                    chiz::Constraint::fixed(1)
                );
            } else {
                (void)rows.child(
                    chiz::Paragraph{std::format("  · {}", tasks[i].name)}
                        .with_style(theme.style(chiz::ThemeToken::TextMuted)),
                    chiz::Constraint::fixed(1)
                );
            }
        }

        const std::string status_label = finished ? "All tasks completed!" : "Building...";
        (void)rows.child(
            chiz::Gauge{}
                .ratio(overall_progress())
                .label(status_label)
                .show_percent(true)
                .bar_style(theme.style(chiz::ThemeToken::Accent))
                .track_style(theme.style(chiz::ThemeToken::Surface)),
            chiz::Constraint::fixed(1)
        );

        return chiz::AnyWidget{
            chiz::Block{}
                .title("Inline Viewport")
                .borders(chiz::Borders::Top | chiz::Borders::Bottom)
                .border_style(theme.style(chiz::ThemeToken::Border))
                .title_style(theme.style(chiz::ThemeToken::BorderFocused))
                .child(std::move(rows))
        };
    }
};

} // namespace

int main() {
    InlineProgressApp app;

    chiz::RunConfig config{};
    config.viewport_mode = chiz::ViewportMode::Inline;
    config.inline_height = 7;
    config.clear_inline_on_exit = false;
    config.query_colors = true;
    config.query_timeout = 80ms;

    if (auto res = chiz::run_app(app, config); !res) {
        std::println(std::cerr, "chiz_inline error: {}", res.error().message);
        return 1;
    }
    return 0;
}

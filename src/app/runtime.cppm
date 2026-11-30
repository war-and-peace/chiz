export module chiz:app.runtime;

import std;
import :core.error;
import :core.geometry;
import :core.style;
import :core.theme;
import :terminal.backend;
import :terminal.memory;
import :terminal.linux;
import :terminal.osc;
import :buffer;
import :buffer.renderer;
import :input.event;
import :input.parser;
import :widgets.base;
import :app.focus;
import :app.command;

export namespace chiz {

enum class ViewportMode : std::uint8_t {
    Fullscreen, // Alternate screen buffer (DECSET 1049)
    Inline,     // Main screen fixed-height region preserving terminal scrollback
};

/// Read-only runtime context passed to MVU `on_event()` and `view()`.
struct AppContext {
    Size terminal_size{};
    const HitMap* hit_map = nullptr;
    const FocusManager* focus = nullptr;
    RenderStats last_render{};
    TerminalColors terminal_colors{};
    ColorSupport color_support = ColorSupport::TrueColor;

    [[nodiscard]] std::optional<WidgetId> hit_test(Point p) const noexcept {
        return hit_map ? hit_map->hit_test(p) : std::nullopt;
    }

    [[nodiscard]] std::optional<Rect> bounds_of(WidgetId id) const noexcept {
        return hit_map ? hit_map->bounds_of(id) : std::nullopt;
    }

    [[nodiscard]] bool is_focused(WidgetId id) const noexcept {
        return focus != nullptr && focus->is_focused(id);
    }

    [[nodiscard]] std::optional<WidgetId> focused_id() const noexcept {
        return focus ? focus->focused() : std::nullopt;
    }

    [[nodiscard]] Theme adaptive_theme() const {
        return Theme::adaptive(terminal_colors, color_support);
    }
};

/// Compile-time Elm/MVU Application contract.
/// Supports either `app.view(const AppContext&)` or parameterless `app.view()`.
template <typename App>
concept Application = requires(
    App& app,
    const App& capp,
    typename App::Message msg,
    const Event& ev,
    const AppContext& ctx
) {
    typename App::Message;
    { app.on_event(ev, ctx) } -> std::same_as<std::optional<typename App::Message>>;
    { app.update(std::move(msg)) } -> std::same_as<Command<typename App::Message>>;
    requires (
        requires { { capp.view(ctx) } -> Widget; } ||
        requires { { capp.view() } -> Widget; }
    );
};

struct RunConfig {
    TerminalConfig terminal{};
    ViewportMode viewport_mode = ViewportMode::Fullscreen;
    std::uint16_t inline_height = 8;
    bool clear_inline_on_exit = false;
    bool query_colors = false;
    std::chrono::milliseconds query_timeout{80};
    Style clear_style{};
    std::uint16_t max_fps = 60;
    bool auto_focus_navigation = true; // Tab / Shift+Tab & click-to-focus when focus_order() is provided
};

namespace detail {

template <Application App>
auto call_view(const App& app, const AppContext& ctx) {
    if constexpr (requires { { app.view(ctx) } -> Widget; }) {
        return app.view(ctx);
    } else {
        return app.view();
    }
}

template <Application App>
void sync_focus_order(const App& app, FocusManager& focus) {
    if constexpr (requires { { app.focus_order() } -> std::convertible_to<std::vector<WidgetId>>; }) {
        focus.set_order(app.focus_order());
    }
}

template <Application App>
Command<typename App::Message> call_init(App& app) {
    if constexpr (requires { { app.init() } -> std::same_as<Command<typename App::Message>>; }) {
        return app.init();
    } else {
        return Command<typename App::Message>::none();
    }
}

template <Application App>
Subscription<typename App::Message> call_subscription(const App& app) {
    if constexpr (requires { { app.subscription() } -> std::same_as<Subscription<typename App::Message>>; }) {
        return app.subscription();
    } else {
        return Subscription<typename App::Message>::none();
    }
}

} // namespace detail

/// Production Elm/MVU runtime driving an Application on LinuxBackend (epoll + 0% idle CPU).
template <Application App>
[[nodiscard]] Result<void> run_app(App& app, RunConfig config = {}) {
    using Msg = typename App::Message;

    if (config.viewport_mode == ViewportMode::Inline) {
        config.terminal.alternate_screen = false;
    }

    auto backend_res = LinuxBackend::open(config.terminal);
    if (!backend_res) {
        return std::unexpected{std::move(backend_res.error())};
    }
    LinuxBackend& backend = *backend_res;

    DiffRenderer renderer;
    VtParser parser;
    HitMap hit_map;
    FocusManager focus;
    RenderStats last_stats{};
    TerminalColors detected_colors{};
    std::vector<Event> startup_events;

    if (config.query_colors) {
        if (auto c = backend.query_terminal_colors(parser, startup_events, config.query_timeout); c) {
            detected_colors = *c;
        }
    }

    std::uint16_t inline_origin = 0;
    const bool is_inline = (config.viewport_mode == ViewportMode::Inline);
    if (is_inline) {
        auto origin_res = backend.prepare_inline_region(config.inline_height, parser, startup_events);
        if (!origin_res) {
            return std::unexpected{std::move(origin_res.error())};
        }
        inline_origin = *origin_res;
        renderer.set_origin_row(inline_origin);
    }

    const auto effective_size = [&]() -> Size {
        const Size term_sz = backend.size();
        if (!is_inline) {
            return term_sz;
        }
        return Size{term_sz.width, std::min(config.inline_height, term_sz.height)};
    };

    std::mutex inbox_mutex;
    std::deque<Msg> async_inbox;
    std::vector<std::jthread> workers;

    bool running = true;
    bool dirty = true;
    std::optional<std::chrono::milliseconds> active_tick_interval{};
    Subscription<Msg> active_sub = Subscription<Msg>::none();

    const auto make_ctx = [&]() -> AppContext {
        return AppContext{
            effective_size(),
            &hit_map,
            &focus,
            last_stats,
            detected_colors,
            backend.capabilities().colors
        };
    };

    const auto refresh_subscription = [&]() -> Result<void> {
        active_sub = detail::call_subscription(app);
        if (active_sub.tick_interval != active_tick_interval) {
            if (auto r = backend.set_tick_interval(active_sub.tick_interval); !r) {
                return r;
            }
            active_tick_interval = active_sub.tick_interval;
        }
        return {};
    };

    const auto execute_command = [&](this auto&& self, Command<Msg> cmd) -> void {
        if (cmd.should_quit()) {
            running = false;
        }
        for (auto& msg : cmd.take_immediate()) {
            if (!running) break;
            dirty = true;
            auto next = app.update(std::move(msg));
            self(std::move(next));
        }
        for (auto& task : cmd.take_async_tasks()) {
            if (!running) break;
            workers.emplace_back([t = std::move(task), &inbox_mutex, &async_inbox, &backend]() mutable {
                if (auto result = t(); result.has_value()) {
                    {
                        std::scoped_lock lock{inbox_mutex};
                        async_inbox.push_back(std::move(*result));
                    }
                    backend.wake();
                }
            });
        }
    };

    const auto render_frame = [&]() -> Result<void> {
        detail::sync_focus_order(app, focus);
        const Size sz = effective_size();
        if (is_inline) {
            const Size term_sz = backend.size();
            const std::uint16_t max_orig = (term_sz.height > sz.height)
                ? static_cast<std::uint16_t>(term_sz.height - sz.height)
                : 0;
            inline_origin = std::min(inline_origin, max_orig);
            renderer.set_origin_row(inline_origin);
        }
        auto vp = renderer.begin_frame(sz, config.clear_style, &hit_map);
        auto root = detail::call_view(app, make_ctx());
        root.render(vp);
        auto stats = renderer.end_frame(backend);
        if (!stats) {
            return std::unexpected{std::move(stats.error())};
        }
        last_stats = *stats;
        dirty = false;
        return {};
    };

    detail::sync_focus_order(app, focus);
    execute_command(detail::call_init(app));
    if (auto r = refresh_subscription(); !r) {
        return r;
    }

    const auto min_frame_period = (config.max_fps > 0)
        ? std::chrono::milliseconds{1000 / config.max_fps}
        : std::chrono::milliseconds{0};
    auto last_draw = std::chrono::steady_clock::now() - min_frame_period;

    if (running) {
        if (auto r = render_frame(); !r) {
            return r;
        }
        last_draw = std::chrono::steady_clock::now();
    }

    std::vector<Event> events = std::move(startup_events);
    while (running) {
        if (events.empty()) {
            std::optional<std::chrono::milliseconds> poll_timeout = std::nullopt;
            if (dirty && min_frame_period.count() > 0) {
                const auto elapsed = std::chrono::steady_clock::now() - last_draw;
                if (elapsed >= min_frame_period) {
                    if (auto r = render_frame(); !r) {
                        return r;
                    }
                    last_draw = std::chrono::steady_clock::now();
                    continue;
                }
                poll_timeout = std::chrono::duration_cast<std::chrono::milliseconds>(
                    min_frame_period - elapsed
                );
                if (poll_timeout->count() < 1) {
                    poll_timeout = std::chrono::milliseconds{1};
                }
            }

            auto poll_res = backend.poll_events(parser, events, poll_timeout);
            if (!poll_res) {
                return std::unexpected{std::move(poll_res.error())};
            }
            if (poll_res->interrupted) {
                break;
            }
        }

        // Drain any messages produced by background workers.
        std::deque<Msg> drained;
        {
            std::scoped_lock lock{inbox_mutex};
            drained.swap(async_inbox);
        }
        for (auto& msg : drained) {
            dirty = true;
            execute_command(app.update(std::move(msg)));
            if (!running) break;
        }
        if (!running) break;

        for (Event ev : events) {
            if (std::holds_alternative<ResizeEvent>(ev)) {
                dirty = true;
            }

            // Translate mouse coordinates into inline viewport space when running inline.
            if (is_inline) {
                if (auto* mouse = std::get_if<MouseEvent>(&ev)) {
                    const std::int32_t rel_y = static_cast<std::int32_t>(mouse->position.y) - inline_origin;
                    if (rel_y < 0 || rel_y >= effective_size().height) {
                        continue;
                    }
                    mouse->position.y = static_cast<std::int16_t>(rel_y);
                }
            }

            if (const auto* key = std::get_if<KeyEvent>(&ev)) {
                if (key->is_ctrl(U'l')) {
                    renderer.invalidate();
                    dirty = true;
                }
            }

            // Click-to-focus before dispatching mouse down to the app.
            if (config.auto_focus_navigation) {
                if (const auto* mouse = std::get_if<MouseEvent>(&ev);
                    mouse != nullptr && mouse->kind == MouseEventKind::Down) {
                    if (const auto hit = hit_map.hit_test(mouse->position);
                        hit.has_value() && focus.contains(*hit)) {
                        if (!focus.is_focused(*hit)) {
                            focus.focus(*hit);
                            dirty = true;
                        }
                    }
                }
            }

            if (const auto* tick = std::get_if<TickEvent>(&ev)) {
                if (active_sub.on_tick) {
                    dirty = true;
                    execute_command(app.update(active_sub.on_tick(*tick)));
                    if (!running) break;
                }
                continue;
            }

            if (auto msg = app.on_event(ev, make_ctx()); msg.has_value()) {
                dirty = true;
                execute_command(app.update(std::move(*msg)));
                if (!running) break;
            } else if (config.auto_focus_navigation) {
                if (const auto* key = std::get_if<KeyEvent>(&ev)) {
                    if (key->code == KeyCode::Tab && key->modifiers == KeyModifiers::None) {
                        focus.focus_next();
                        dirty = true;
                    } else if (key->code == KeyCode::BackTab) {
                        focus.focus_prev();
                        dirty = true;
                    }
                }
            }
        }
        events.clear();

        if (!running) break;

        if (auto r = refresh_subscription(); !r) {
            return r;
        }

        if (dirty) {
            const auto elapsed = std::chrono::steady_clock::now() - last_draw;
            if (elapsed >= min_frame_period) {
                if (auto r = render_frame(); !r) {
                    return r;
                }
                last_draw = std::chrono::steady_clock::now();
            }
        }
    }

    if (is_inline) {
        (void)backend.finish_inline_region(
            inline_origin,
            effective_size().height,
            config.clear_inline_on_exit
        );
    }

    return {};
}

/// Deterministic headless MVU test driver running any Application over MemoryBackend.
template <Application App>
class TestHarness {
public:
    using Msg = typename App::Message;

    explicit TestHarness(App app, Size size, Capabilities caps = {})
        : app_{std::move(app)}, backend_{size, caps} {
        detail::sync_focus_order(app_, focus_);
        execute_command(detail::call_init(app_));
        render();
    }

    void render() {
        detail::sync_focus_order(app_, focus_);
        auto vp = renderer_.begin_frame(backend_.size(), {}, &hit_map_);
        auto root = detail::call_view(app_, context());
        root.render(vp);
        if (auto stats = renderer_.end_frame(backend_); stats.has_value()) {
            last_stats_ = *stats;
        }
    }

    void dispatch(Msg msg) {
        if (!running_) return;
        execute_command(app_.update(std::move(msg)));
        render();
    }

    void send_event(const Event& ev) {
        if (!running_) return;

        if (const auto* resize = std::get_if<ResizeEvent>(&ev)) {
            backend_.resize(resize->size);
        }

        if (const auto* mouse = std::get_if<MouseEvent>(&ev);
            mouse != nullptr && mouse->kind == MouseEventKind::Down) {
            if (const auto hit = hit_map_.hit_test(mouse->position);
                hit.has_value() && focus_.contains(*hit)) {
                focus_.focus(*hit);
            }
        }

        if (const auto* tick = std::get_if<TickEvent>(&ev)) {
            auto sub = detail::call_subscription(app_);
            if (sub.on_tick) {
                execute_command(app_.update(sub.on_tick(*tick)));
                render();
                return;
            }
        }

        if (auto msg = app_.on_event(ev, context()); msg.has_value()) {
            execute_command(app_.update(std::move(*msg)));
        } else if (const auto* key = std::get_if<KeyEvent>(&ev)) {
            if (key->code == KeyCode::Tab && key->modifiers == KeyModifiers::None) {
                focus_.focus_next();
            } else if (key->code == KeyCode::BackTab) {
                focus_.focus_prev();
            }
        }

        render();
    }

    void click(Point p, MouseButton btn = MouseButton::Left) {
        send_event(MouseEvent{p, btn, MouseEventKind::Down});
    }

    void click_widget(WidgetId id, MouseButton btn = MouseButton::Left) {
        if (const auto r = hit_map_.bounds_of(id); r.has_value()) {
            click(r->position(), btn);
        }
    }

    /// Executes any queued async Command::perform tasks synchronously for deterministic testing.
    void run_pending_tasks() {
        while (!pending_tasks_.empty() && running_) {
            auto tasks = std::move(pending_tasks_);
            pending_tasks_.clear();
            for (auto& task : tasks) {
                if (auto msg = task(); msg.has_value()) {
                    execute_command(app_.update(std::move(*msg)));
                }
            }
            render();
        }
    }

    [[nodiscard]] AppContext context() const noexcept {
        return AppContext{backend_.size(), &hit_map_, &focus_, last_stats_};
    }

    [[nodiscard]] std::string screen_text() const {
        return renderer_.front_buffer().to_plain_text();
    }

    [[nodiscard]] bool is_running() const noexcept { return running_; }
    [[nodiscard]] App& app() noexcept { return app_; }
    [[nodiscard]] const App& app() const noexcept { return app_; }
    [[nodiscard]] const HitMap& hit_map() const noexcept { return hit_map_; }
    [[nodiscard]] const FocusManager& focus() const noexcept { return focus_; }
    [[nodiscard]] const MemoryBackend& backend() const noexcept { return backend_; }

private:
    void execute_command(Command<Msg> cmd) {
        if (cmd.should_quit()) {
            running_ = false;
        }
        for (auto& msg : cmd.take_immediate()) {
            if (!running_) break;
            execute_command(app_.update(std::move(msg)));
        }
        for (auto& task : cmd.take_async_tasks()) {
            if (!running_) break;
            pending_tasks_.push_back(std::move(task));
        }
    }

    App app_;
    MemoryBackend backend_;
    DiffRenderer renderer_{};
    HitMap hit_map_{};
    FocusManager focus_{};
    RenderStats last_stats_{};
    std::vector<typename Command<Msg>::AsyncTask> pending_tasks_{};
    bool running_ = true;
};

} // namespace chiz

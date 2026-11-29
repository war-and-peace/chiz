export module chiz:app.command;

import std;
import :input.event;

export namespace chiz {

/// Side-effect returned from Elm/MVU `update(Message)`: quit, immediate message(s),
/// background async task(s) via C++23 `std::move_only_function`, or a batch of commands.
template <typename Msg>
class Command {
public:
    using AsyncTask = std::move_only_function<std::optional<Msg>()>;

    Command() = default;
    Command(Command&&) noexcept = default;
    Command& operator=(Command&&) noexcept = default;
    Command(const Command&) = delete;
    Command& operator=(const Command&) = delete;

    [[nodiscard]] static Command none() noexcept {
        return Command{};
    }

    [[nodiscard]] static Command quit() noexcept {
        Command cmd;
        cmd.quit_ = true;
        return cmd;
    }

    [[nodiscard]] static Command message(Msg msg) {
        Command cmd;
        cmd.immediate_.push_back(std::move(msg));
        return cmd;
    }

    /// Runs `task` on a background worker thread and dispatches the returned message
    /// back into the MVU event loop via eventfd wakeup.
    [[nodiscard]] static Command perform(AsyncTask task) {
        Command cmd;
        if (task) {
            cmd.async_tasks_.push_back(std::move(task));
        }
        return cmd;
    }

    template <typename... Cmds>
        requires (std::same_as<std::remove_cvref_t<Cmds>, Command> && ...)
    [[nodiscard]] static Command batch(Cmds&&... cmds) {
        Command out;
        (out.append(std::forward<Cmds>(cmds)), ...);
        return out;
    }

    void append(Command&& other) {
        quit_ = quit_ || other.quit_;
        for (auto& m : other.immediate_) {
            immediate_.push_back(std::move(m));
        }
        for (auto& t : other.async_tasks_) {
            async_tasks_.push_back(std::move(t));
        }
        other.quit_ = false;
        other.immediate_.clear();
        other.async_tasks_.clear();
    }

    [[nodiscard]] bool empty() const noexcept {
        return !quit_ && immediate_.empty() && async_tasks_.empty();
    }

    [[nodiscard]] bool should_quit() const noexcept { return quit_; }
    [[nodiscard]] std::vector<Msg> take_immediate() noexcept { return std::move(immediate_); }
    [[nodiscard]] std::vector<AsyncTask> take_async_tasks() noexcept { return std::move(async_tasks_); }

private:
    bool quit_ = false;
    std::vector<Msg> immediate_{};
    std::vector<AsyncTask> async_tasks_{};
};

/// Declarative event source subscription (e.g., periodic kernel timerfd ticks).
template <typename Msg>
struct Subscription {
    using TickMapper = std::move_only_function<Msg(TickEvent)>;

    std::optional<std::chrono::milliseconds> tick_interval{};
    TickMapper on_tick{};

    [[nodiscard]] static Subscription none() noexcept {
        return Subscription{};
    }

    [[nodiscard]] static Subscription every(
        std::chrono::milliseconds interval,
        TickMapper mapper
    ) {
        Subscription sub;
        sub.tick_interval = interval;
        sub.on_tick = std::move(mapper);
        return sub;
    }
};

} // namespace chiz

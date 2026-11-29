export module chiz:app.command;

import std;
import :input.event;

export namespace chiz {

/// Side-effect returned from Elm/MVU `update(Message)`: quit, immediate message,
/// background async task (`std::move_only_function`), or a batch of commands.
template <typename Msg>
class Command {
public:
    using AsyncTask = std::move_only_function<std::optional<Msg>()>;

    struct QuitAction {};
    struct ImmediateAction {
        Msg msg;
    };
    struct AsyncAction {
        AsyncTask task;
    };

    using Action = std::variant<QuitAction, ImmediateAction, AsyncAction>;

    Command() = default;
    Command(Command&&) noexcept = default;
    Command& operator=(Command&&) noexcept = default;
    Command(const Command&) = delete;
    Command& operator=(const Command&) = delete;

    [[nodiscard]] static Command none() noexcept {
        return Command{};
    }

    [[nodiscard]] static Command quit() {
        Command cmd;
        cmd.actions_.emplace_back(QuitAction{});
        return cmd;
    }

    [[nodiscard]] static Command message(Msg msg) {
        Command cmd;
        cmd.actions_.emplace_back(ImmediateAction{std::move(msg)});
        return cmd;
    }

    /// Runs `task` on a background worker thread and dispatches the returned message
    /// back into the MVU event loop via eventfd wakeup.
    [[nodiscard]] static Command perform(AsyncTask task) {
        Command cmd;
        if (task) {
            cmd.actions_.emplace_back(AsyncAction{std::move(task)});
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
        for (auto& act : other.actions_) {
            actions_.push_back(std::move(act));
        }
        other.actions_.clear();
    }

    [[nodiscard]] bool empty() const noexcept {
        return actions_.empty();
    }

    [[nodiscard]] std::vector<Action> take_actions() noexcept {
        return std::move(actions_);
    }

private:
    std::vector<Action> actions_{};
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

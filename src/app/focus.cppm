export module chiz:app.focus;

import std;
import :core.geometry;

namespace chiz::detail {

[[nodiscard]] constexpr std::uint64_t fnv1a_64(std::string_view sv) noexcept {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const char ch : sv) {
        hash ^= static_cast<std::uint8_t>(ch);
        hash *= 1099511628211ULL;
    }
    return hash == 0ULL ? 1ULL : hash;
}

} // namespace chiz::detail

export namespace chiz {

/// Lightweight 64-bit widget identifier for mouse hit-testing and keyboard focus.
struct WidgetId {
    std::uint64_t value = 0;

    [[nodiscard]] static constexpr WidgetId none() noexcept {
        return WidgetId{0};
    }

    [[nodiscard]] static constexpr WidgetId from_name(std::string_view name) noexcept {
        return name.empty() ? WidgetId{0} : WidgetId{detail::fnv1a_64(name)};
    }

    /// Derives a child ID (e.g., for tab items or list rows) without allocating strings.
    [[nodiscard]] constexpr WidgetId child(std::uint64_t index) const noexcept {
        if (value == 0) {
            return WidgetId{0};
        }
        std::uint64_t h = value ^ (index + 0x9e3779b97f4a7c15ULL);
        h *= 1099511628211ULL;
        return WidgetId{h == 0ULL ? 1ULL : h};
    }

    [[nodiscard]] constexpr bool valid() const noexcept {
        return value != 0;
    }

    [[nodiscard]] constexpr explicit operator bool() const noexcept {
        return valid();
    }

    [[nodiscard]] constexpr bool operator==(const WidgetId&) const noexcept = default;
    [[nodiscard]] constexpr auto operator<=>(const WidgetId&) const noexcept = default;
};

namespace literals {

[[nodiscard]] consteval WidgetId operator""_id(const char* str, std::size_t len) noexcept {
    return WidgetId::from_name(std::string_view{str, len});
}

} // namespace literals

/// Per-frame registry of rendered widget hit boxes in paint order (topmost wins on hit_test).
class HitMap {
public:
    struct Entry {
        WidgetId id{};
        Rect bounds{};
    };

    void clear() noexcept {
        entries_.clear();
    }

    void record(WidgetId id, Rect bounds) {
        if (id.valid() && !bounds.empty()) {
            entries_.push_back(Entry{id, bounds});
        }
    }

    /// Returns the topmost (most recently painted) WidgetId containing `point`.
    [[nodiscard]] std::optional<WidgetId> hit_test(Point point) const noexcept;

    /// Returns the topmost recorded bounding box for `id`.
    [[nodiscard]] std::optional<Rect> bounds_of(WidgetId id) const noexcept;

    [[nodiscard]] std::span<const Entry> entries() const noexcept {
        return entries_;
    }

private:
    std::vector<Entry> entries_{};
};

/// Manages keyboard focus order (Tab / Shift+Tab) across focusable widgets.
class FocusManager {
public:
    /// Updates the focus ring order for the current frame, preserving focus if still present.
    void set_order(std::vector<WidgetId> order);

    void focus(WidgetId id) noexcept;
    void blur() noexcept { focused_.reset(); }

    void focus_next() noexcept;
    void focus_prev() noexcept;

    [[nodiscard]] bool is_focused(WidgetId id) const noexcept {
        return id.valid() && focused_.has_value() && *focused_ == id;
    }

    [[nodiscard]] std::optional<WidgetId> focused() const noexcept {
        return focused_;
    }

    [[nodiscard]] bool contains(WidgetId id) const noexcept;
    [[nodiscard]] std::span<const WidgetId> order() const noexcept { return order_; }

private:
    std::vector<WidgetId> order_{};
    std::optional<WidgetId> focused_{};
};

} // namespace chiz

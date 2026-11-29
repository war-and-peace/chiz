module chiz;

import std;

namespace chiz {

std::optional<WidgetId> HitMap::hit_test(Point point) const noexcept {
    for (const auto& entry : entries_ | std::views::reverse) {
        if (entry.bounds.contains(point)) {
            return entry.id;
        }
    }
    return std::nullopt;
}

std::optional<Rect> HitMap::bounds_of(WidgetId id) const noexcept {
    if (!id.valid()) {
        return std::nullopt;
    }
    for (const auto& entry : entries_ | std::views::reverse) {
        if (entry.id == id) {
            return entry.bounds;
        }
    }
    return std::nullopt;
}

void FocusManager::set_order(std::vector<WidgetId> order) {
    order_ = std::move(order);
    if (order_.empty()) {
        focused_.reset();
        return;
    }
    if (!focused_.has_value() || !contains(*focused_)) {
        focused_ = order_.front();
    }
}

bool FocusManager::contains(WidgetId id) const noexcept {
    return id.valid() && std::ranges::find(order_, id) != order_.end();
}

void FocusManager::focus(WidgetId id) noexcept {
    if (!id.valid()) {
        focused_.reset();
        return;
    }
    if (order_.empty() || contains(id)) {
        focused_ = id;
    }
}

void FocusManager::focus_next() noexcept {
    if (order_.empty()) {
        focused_.reset();
        return;
    }
    if (!focused_.has_value()) {
        focused_ = order_.front();
        return;
    }
    const auto it = std::ranges::find(order_, *focused_);
    if (it == order_.end()) {
        focused_ = order_.front();
        return;
    }
    const auto next_idx = static_cast<std::size_t>(std::distance(order_.begin(), it) + 1) % order_.size();
    focused_ = order_[next_idx];
}

void FocusManager::focus_prev() noexcept {
    if (order_.empty()) {
        focused_.reset();
        return;
    }
    if (!focused_.has_value()) {
        focused_ = order_.back();
        return;
    }
    const auto it = std::ranges::find(order_, *focused_);
    if (it == order_.end()) {
        focused_ = order_.back();
        return;
    }
    const auto idx = static_cast<std::size_t>(std::distance(order_.begin(), it));
    const auto prev_idx = (idx == 0uz) ? (order_.size() - 1uz) : (idx - 1uz);
    focused_ = order_[prev_idx];
}

} // namespace chiz

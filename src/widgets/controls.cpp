module chiz;

import std;

namespace chiz {

Size Button::measure(Size available) const {
    const std::size_t w = display_width(label_) + 4uz; // "[ label ]"
    return Size{
        static_cast<std::uint16_t>(std::min<std::size_t>(w, available.width)),
        std::min<std::uint16_t>(1, available.height)
    };
}

void Button::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    vp.record_hit(id_);

    const Style effective = focused_
        ? (focused_style_.has_value() ? style.patch(*focused_style_) : style.patch(Style{}.reverse().bold()))
        : style;

    vp.fill(effective);
    const std::string text = focused_
        ? std::format("▸ {} ◂", label_)
        : std::format("[ {} ]", label_);

    const auto mid_y = static_cast<std::int16_t>(vp.size().height / 2U);
    vp.put_line(mid_y, Line{text, effective, Alignment::Center});
}

Size Checkbox::measure(Size available) const {
    const std::size_t w = 4uz + display_width(label_); // "[✓] " + label
    return Size{
        static_cast<std::uint16_t>(std::min<std::size_t>(w, available.width)),
        std::min<std::uint16_t>(1, available.height)
    };
}

void Checkbox::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    vp.record_hit(id_);

    const Style effective = focused_
        ? (focused_style_.has_value() ? style.patch(*focused_style_) : style.patch(Style{}.bold().underline()))
        : style;

    if (!effective.bg.is_default()) {
        vp.fill(effective);
    }

    const std::string text = std::format("[{}] {}", checked_ ? "✓" : " ", label_);
    const auto mid_y = static_cast<std::int16_t>(vp.size().height / 2U);
    vp.put_text(0, mid_y, text, effective);
}

Size Tabs::measure(Size available) const {
    std::size_t w = 0;
    const std::size_t div_w = display_width(divider_);
    for (std::size_t i = 0; i < titles_.size(); ++i) {
        if (i > 0) w += div_w;
        w += display_width(titles_[i]) + 2uz;
    }
    return Size{
        static_cast<std::uint16_t>(std::min<std::size_t>(w, available.width)),
        std::min<std::uint16_t>(1, available.height)
    };
}

void Tabs::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    if (!style.bg.is_default()) {
        vp.fill(style);
    }

    const Style active = active_style_.has_value()
        ? style.patch(*active_style_)
        : style.patch(Style{}.bold().reverse());

    std::int16_t x = 0;
    const std::uint16_t max_w = vp.size().width;

    for (std::size_t i = 0; i < titles_.size(); ++i) {
        if (static_cast<std::uint16_t>(x) >= max_w) {
            break;
        }
        if (i > 0 && !divider_.empty()) {
            const auto adv = vp.put_text(x, 0, divider_, style);
            x = static_cast<std::int16_t>(x + adv);
            if (static_cast<std::uint16_t>(x) >= max_w) {
                break;
            }
        }

        const std::string tab_text = std::format(" {} ", titles_[i]);
        const Style tab_style = (i == selected_) ? active : style;
        const auto adv = vp.put_text(x, 0, tab_text, tab_style);
        if (id_.valid() && adv > 0) {
            vp.record_hit(id_.child(static_cast<std::uint64_t>(i)), Rect{x, 0, adv, 1});
        }
        x = static_cast<std::int16_t>(x + adv);
    }
}

Size Scrollbar::measure(Size available) const noexcept {
    if (direction_ == Direction::Vertical) {
        return Size{std::min<std::uint16_t>(1, available.width), available.height};
    }
    return Size{available.width, std::min<std::uint16_t>(1, available.height)};
}

void Scrollbar::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    const Size sz = vp.size();
    const std::uint16_t track_len = (direction_ == Direction::Vertical) ? sz.height : sz.width;
    if (track_len == 0) {
        return;
    }

    const Style thumb = thumb_style_.has_value() ? style.patch(*thumb_style_) : style.patch(Style{}.bold());
    const std::string_view track_ch = (direction_ == Direction::Vertical) ? "│" : "─";
    const std::string_view thumb_ch = (direction_ == Direction::Vertical) ? "┃" : "━";

    std::uint16_t thumb_start = 0;
    std::uint16_t thumb_size = track_len;

    if (content_len_ > viewport_len_ && content_len_ > 0) {
        const double ratio = static_cast<double>(std::max<std::size_t>(viewport_len_, 1uz))
            / static_cast<double>(content_len_);
        thumb_size = static_cast<std::uint16_t>(
            std::clamp<std::size_t>(
                static_cast<std::size_t>(std::lround(ratio * track_len)),
                1uz,
                track_len
            )
        );
        const std::size_t max_offset = content_len_ - viewport_len_;
        const std::size_t clamped_off = std::min(offset_, max_offset);
        const double pos_ratio = static_cast<double>(clamped_off) / static_cast<double>(max_offset);
        thumb_start = static_cast<std::uint16_t>(
            std::lround(pos_ratio * static_cast<double>(track_len - thumb_size))
        );
    }

    for (std::uint16_t i = 0; i < track_len; ++i) {
        const bool in_thumb = (i >= thumb_start && i < thumb_start + thumb_size);
        const Grapheme g{in_thumb ? thumb_ch : track_ch, 1};
        const Style s = in_thumb ? thumb : style;
        if (direction_ == Direction::Vertical) {
            vp.put_cell(0, static_cast<std::int16_t>(i), g, s);
        } else {
            vp.put_cell(static_cast<std::int16_t>(i), 0, g, s);
        }
    }
}

double SplitPane::ratio_from_point(Direction dir, Rect bounds, Point point) noexcept {
    if (bounds.empty()) {
        return 0.5;
    }
    if (dir == Direction::Horizontal) {
        const double rel = static_cast<double>(point.x - bounds.x) / static_cast<double>(bounds.width);
        return std::clamp(rel, 0.1, 0.9);
    }
    const double rel = static_cast<double>(point.y - bounds.y) / static_cast<double>(bounds.height);
    return std::clamp(rel, 0.1, 0.9);
}

void SplitPane::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    const Size sz = vp.size();
    const Style div_style = divider_style_.has_value() ? style.patch(*divider_style_) : style;

    if (direction_ == Direction::Horizontal) {
        if (sz.width < 3) {
            first_.render(vp);
            return;
        }
        const std::uint16_t usable = static_cast<std::uint16_t>(sz.width - 1U);
        const auto first_w = static_cast<std::uint16_t>(
            std::clamp<std::int32_t>(
                static_cast<std::int32_t>(std::lround(ratio_ * usable)),
                1,
                static_cast<std::int32_t>(usable - 1U)
            )
        );
        const auto second_w = static_cast<std::uint16_t>(usable - first_w);

        Viewport left_vp = vp.subview(Rect{0, 0, first_w, sz.height});
        first_.render(left_vp);

        const Rect div_rect{static_cast<std::int16_t>(first_w), 0, 1, sz.height};
        vp.record_hit(id_, div_rect);
        for (std::uint16_t y = 0; y < sz.height; ++y) {
            vp.put_cell(static_cast<std::int16_t>(first_w), static_cast<std::int16_t>(y), Grapheme{"│", 1}, div_style);
        }

        Viewport right_vp = vp.subview(Rect{static_cast<std::int16_t>(first_w + 1U), 0, second_w, sz.height});
        second_.render(right_vp);
        return;
    }

    if (sz.height < 3) {
        first_.render(vp);
        return;
    }
    const std::uint16_t usable = static_cast<std::uint16_t>(sz.height - 1U);
    const auto first_h = static_cast<std::uint16_t>(
        std::clamp<std::int32_t>(
            static_cast<std::int32_t>(std::lround(ratio_ * usable)),
            1,
            static_cast<std::int32_t>(usable - 1U)
        )
    );
    const auto second_h = static_cast<std::uint16_t>(usable - first_h);

    Viewport top_vp = vp.subview(Rect{0, 0, sz.width, first_h});
    first_.render(top_vp);

    const Rect div_rect{0, static_cast<std::int16_t>(first_h), sz.width, 1};
    vp.record_hit(id_, div_rect);
    for (std::uint16_t x = 0; x < sz.width; ++x) {
        vp.put_cell(static_cast<std::int16_t>(x), static_cast<std::int16_t>(first_h), Grapheme{"─", 1}, div_style);
    }

    Viewport bot_vp = vp.subview(Rect{0, static_cast<std::int16_t>(first_h + 1U), sz.width, second_h});
    second_.render(bot_vp);
}

void Modal::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }
    const Rect box_rect = center_rect(Rect::from_size(vp.size()), size_);
    if (box_rect.empty()) {
        return;
    }

    Viewport modal_vp = vp.subview(box_rect);
    modal_vp.record_hit(id_);

    Block frame;
    (void)frame.with_style(style)
        .border_set(BorderSet::Double)
        .padding(Padding::all(1));
    if (!title_.empty()) {
        (void)frame.title(title_, Alignment::Center);
    }
    if (border_style_.has_value()) {
        (void)frame.border_style(*border_style_);
    }
    if (!child_.empty()) {
        (void)frame.child(child_);
    }
    frame.render(modal_vp);
}

} // namespace chiz

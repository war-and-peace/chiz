module chiz;

import std;

namespace chiz {

using namespace literals;

namespace {

constexpr std::array<std::string_view, 10> kBrailleFrames{
    "⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏"
};
constexpr std::array<std::string_view, 4> kLineFrames{"|", "/", "-", "\\"};
constexpr std::array<std::string_view, 6> kArcFrames{"◜", "◠", "◝", "◞", "◡", "◟"};
constexpr std::array<std::string_view, 4> kBoxFrames{"▖", "▘", "▝", "▗"};

[[nodiscard]] constexpr std::string_view toast_icon(ToastLevel level) noexcept {
    switch (level) {
        case ToastLevel::Info:    return "ℹ";
        case ToastLevel::Success: return "✓";
        case ToastLevel::Warning: return "⚠";
        case ToastLevel::Error:   return "✕";
    }
    std::unreachable();
}

[[nodiscard]] constexpr Style toast_border_style(ToastLevel level) noexcept {
    switch (level) {
        case ToastLevel::Info:    return Style{}.with_fg("#89b4fa"_rgb).bold();
        case ToastLevel::Success: return Style{}.with_fg("#a6e3a1"_rgb).bold();
        case ToastLevel::Warning: return Style{}.with_fg("#f9e2af"_rgb).bold();
        case ToastLevel::Error:   return Style{}.with_fg("#f38ba8"_rgb).bold();
    }
    std::unreachable();
}

} // namespace

std::string_view Spinner::current_glyph() const noexcept {
    switch (preset_) {
        case SpinnerStyle::BrailleDots: return kBrailleFrames[frame_ % kBrailleFrames.size()];
        case SpinnerStyle::Line:        return kLineFrames[frame_ % kLineFrames.size()];
        case SpinnerStyle::Arc:         return kArcFrames[frame_ % kArcFrames.size()];
        case SpinnerStyle::BoxBounce:   return kBoxFrames[frame_ % kBoxFrames.size()];
    }
    std::unreachable();
}

Size Spinner::measure(Size available) const {
    const std::size_t w = label_.empty() ? 1uz : (2uz + display_width(label_));
    return Size{
        static_cast<std::uint16_t>(std::min<std::size_t>(w, available.width)),
        std::min<std::uint16_t>(1, available.height)
    };
}

void Spinner::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }
    const auto mid_y = static_cast<std::int16_t>(vp.size().height / 2U);
    vp.put_cell(0, mid_y, Grapheme{current_glyph(), 1}, style);
    if (!label_.empty() && vp.size().width > 2) {
        vp.put_text(2, mid_y, label_, style);
    }
}

void ToastStack::render(Viewport& vp) const {
    if (vp.empty() || items_.empty()) {
        return;
    }

    const Size sz = vp.size();
    const std::uint16_t card_h = 3;
    const std::uint16_t pad_x = (sz.width >= 4) ? 1 : 0;
    const std::uint16_t pad_y = (sz.height >= 5) ? 1 : 0;

    std::int32_t cur_y = (vertical_ == Align::End)
        ? static_cast<std::int32_t>(sz.height) - static_cast<std::int32_t>(pad_y) - static_cast<std::int32_t>(card_h)
        : static_cast<std::int32_t>(pad_y);

    for (const auto& toast : items_) {
        if (cur_y < 0 || cur_y + card_h > static_cast<std::int32_t>(sz.height)) {
            break;
        }

        const std::string line = std::format("{} {}", toast_icon(toast.level), toast.message);
        const std::size_t desired_w = std::clamp<std::size_t>(
            display_width(line) + 4uz,
            12uz,
            std::min<std::size_t>(max_width_, sz.width)
        );
        const auto card_w = static_cast<std::uint16_t>(desired_w);

        std::int16_t card_x = static_cast<std::int16_t>(pad_x);
        if (horizontal_ == Alignment::Center && card_w < sz.width) {
            card_x = static_cast<std::int16_t>((sz.width - card_w) / 2U);
        } else if (horizontal_ == Alignment::Right && card_w + pad_x <= sz.width) {
            card_x = static_cast<std::int16_t>(sz.width - card_w - pad_x);
        } else if (horizontal_ == Alignment::Right) {
            card_x = static_cast<std::int16_t>(sz.width - card_w);
        }

        const Style card_style = style.bg.is_default()
            ? style.patch(Style{}.with_bg("#313244"_rgb).with_fg("#cdd6f4"_rgb))
            : style;
        const Style accent = toast_border_style(toast.level);

        Viewport card_vp = vp.subview(Rect{card_x, static_cast<std::int16_t>(cur_y), card_w, card_h});
        Block{}
            .with_style(card_style)
            .border_set(BorderSet::Rounded)
            .border_style(accent)
            .padding(Padding::symmetric(0, 1))
            .child(Paragraph{line}.wrap(false).with_style(card_style))
            .render(card_vp);

        if (vertical_ == Align::End) {
            cur_y -= card_h;
        } else {
            cur_y += card_h;
        }
    }
}

void ScrollView::render(Viewport& vp) const {
    if (vp.empty() || child_.empty()) {
        return;
    }

    vp.record_hit(id_);
    if (!style.bg.is_default()) {
        vp.fill(style);
    }

    const Size sz = vp.size();
    const std::uint16_t probe_h = explicit_height_.value_or(
        static_cast<std::uint16_t>(std::min<std::uint32_t>(4096U, static_cast<std::uint32_t>(sz.height) + scroll_y_ + 512U))
    );

    // First estimate content height to decide whether to reserve 1 column for the scrollbar.
    const Size measured_full = child_.measure(Size{sz.width, probe_h});
    const std::uint16_t est_h = explicit_height_.value_or(std::max(measured_full.height, sz.height));
    const bool need_sb = show_scrollbar_ && est_h > sz.height && sz.width >= 3;
    const std::uint16_t content_w = need_sb ? static_cast<std::uint16_t>(sz.width - 1U) : sz.width;

    const Size measured = child_.measure(Size{content_w, probe_h});
    const std::uint16_t virt_h = explicit_height_.value_or(std::max(measured.height, sz.height));
    const std::uint16_t virt_w = std::max(measured.width, content_w);

    Buffer scratch{Size{virt_w, virt_h}};
    scratch.clear(style);
    Viewport scratch_vp{scratch, Rect::from_size(scratch.size())};
    child_.render(scratch_vp);

    const std::uint16_t max_sy = (virt_h > sz.height) ? static_cast<std::uint16_t>(virt_h - sz.height) : 0;
    const std::uint16_t sy = std::min(scroll_y_, max_sy);
    const std::uint16_t max_sx = (virt_w > content_w) ? static_cast<std::uint16_t>(virt_w - content_w) : 0;
    const std::uint16_t sx = std::min(scroll_x_, max_sx);

    Viewport content_vp = vp.subview(Rect{0, 0, content_w, sz.height});
    for (std::uint16_t y = 0; y < sz.height; ++y) {
        const auto src_y = static_cast<std::uint16_t>(sy + y);
        if (src_y >= virt_h) break;
        for (std::uint16_t x = 0; x < content_w; ++x) {
            const auto src_x = static_cast<std::uint16_t>(sx + x);
            if (src_x >= virt_w) break;
            const Cell& src = scratch[src_y, src_x];
            if (src.continuation) {
                continue;
            }
            const std::string_view url = scratch.cell_link(src);
            const std::uint16_t link_id = url.empty() ? 0 : vp.buffer().intern_link(url);
            content_vp.put_cell(
                static_cast<std::int16_t>(x),
                static_cast<std::int16_t>(y),
                Grapheme{scratch.cell_symbol(src), src.width},
                src.style,
                link_id
            );
        }
    }

    if (need_sb) {
        Viewport sb_vp = vp.subview(Rect{static_cast<std::int16_t>(content_w), 0, 1, sz.height});
        Scrollbar{Direction::Vertical}
            .with_style(style)
            .content_length(virt_h)
            .viewport_length(sz.height)
            .offset(sy)
            .render(sb_vp);
    }
}

} // namespace chiz

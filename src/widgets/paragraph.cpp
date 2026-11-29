module chiz;

import std;

namespace chiz {

namespace {

[[nodiscard]] std::vector<Line> layout_lines(
    const Text& text,
    std::uint16_t max_width,
    bool wrap,
    std::optional<Alignment> override_align,
    const Style& base_style
) {
    std::vector<Line> out;
    if (max_width == 0) {
        return out;
    }

    for (const auto& src_line : text.lines) {
        Line styled_line;
        styled_line.alignment = override_align.value_or(src_line.alignment);
        for (const auto& sp : src_line.spans) {
            styled_line.spans.emplace_back(sp.content, base_style.patch(sp.style));
        }

        if (wrap) {
            auto wrapped = wrap_line(styled_line, max_width);
            for (auto& wl : wrapped) {
                out.push_back(std::move(wl));
            }
        } else {
            out.push_back(std::move(styled_line));
        }
    }
    return out;
}

} // namespace

Size Paragraph::measure(Size available) const {
    if (available.empty() || text_.empty()) {
        return Size{0, 0};
    }

    const auto lines = layout_lines(text_, available.width, wrap_, alignment_, style);
    std::size_t max_w = 0;
    for (const auto& l : lines) {
        max_w = std::max(max_w, l.display_width());
    }

    return Size{
        static_cast<std::uint16_t>(std::min<std::size_t>(max_w, available.width)),
        static_cast<std::uint16_t>(std::min<std::size_t>(lines.size(), available.height))
    };
}

void Paragraph::render(Viewport& vp) const {
    if (vp.empty()) {
        return;
    }

    if (!style.bg.is_default()) {
        vp.fill(style);
    }

    const Size sz = vp.size();
    const auto lines = layout_lines(text_, sz.width, wrap_, alignment_, style);
    if (scroll_y_ >= lines.size()) {
        return;
    }

    const std::size_t visible = std::min<std::size_t>(lines.size() - scroll_y_, sz.height);
    for (std::size_t row = 0; row < visible; ++row) {
        vp.put_line(static_cast<std::int16_t>(row), lines[scroll_y_ + row]);
    }
}

} // namespace chiz

module chiz;

import std;

namespace chiz {

namespace {

[[nodiscard]] constexpr std::uint8_t rgb_to_ansi16(Color c) noexcept {
    if (c.kind == Color::Kind::Ansi16) {
        return c.r;
    }
    if (c.kind == Color::Kind::Indexed256) {
        return static_cast<std::uint8_t>(c.r < 16 ? c.r : 7);
    }
    const bool r = c.r >= 128;
    const bool g = c.g >= 128;
    const bool b = c.b >= 128;
    const bool bright = (c.r >= 192 || c.g >= 192 || c.b >= 192);
    const std::uint8_t base = static_cast<std::uint8_t>(
        (r ? 1U : 0U) | (g ? 2U : 0U) | (b ? 4U : 0U)
    );
    return static_cast<std::uint8_t>(base + (bright ? 8U : 0U));
}

void append_sgr_param(std::string& out, bool& first, std::string_view param) {
    if (!first) {
        out.push_back(';');
    }
    out.append(param);
    first = false;
}

void append_color_sgr(
    std::string& out,
    bool& first,
    Color color,
    bool is_bg,
    ColorSupport support
) {
    if (support == ColorSupport::None || color.is_default()) {
        return;
    }

    auto sep = [&]() {
        if (!first) out.push_back(';');
        first = false;
    };

    if (color.kind == Color::Kind::Ansi16 || support == ColorSupport::Ansi16) {
        const std::uint8_t idx = rgb_to_ansi16(color);
        const unsigned base = is_bg ? (idx < 8 ? 40U : 100U) : (idx < 8 ? 30U : 90U);
        sep();
        std::format_to(std::back_inserter(out), "{}", base + (idx & 7U));
        return;
    }

    if (color.kind == Color::Kind::Indexed256 || support == ColorSupport::Ansi256) {
        const std::uint8_t idx = color.to_ansi256();
        sep();
        std::format_to(std::back_inserter(out), "{};5;{}", is_bg ? 48 : 38, idx);
        return;
    }

    // TrueColor 24-bit RGB
    sep();
    std::format_to(
        std::back_inserter(out),
        "{};2;{};{};{}",
        is_bg ? 48 : 38,
        color.r,
        color.g,
        color.b
    );
}

void append_modifiers_sgr(std::string& out, bool& first, Modifier mods) {
    if (has_modifier(mods, Modifier::Bold))           append_sgr_param(out, first, "1");
    if (has_modifier(mods, Modifier::Dim))            append_sgr_param(out, first, "2");
    if (has_modifier(mods, Modifier::Italic))         append_sgr_param(out, first, "3");
    if (has_modifier(mods, Modifier::CurlyUnderline)) append_sgr_param(out, first, "4:3");
    else if (has_modifier(mods, Modifier::Underline)) append_sgr_param(out, first, "4");
    if (has_modifier(mods, Modifier::Blink))          append_sgr_param(out, first, "5");
    if (has_modifier(mods, Modifier::Reverse))        append_sgr_param(out, first, "7");
    if (has_modifier(mods, Modifier::Hidden))         append_sgr_param(out, first, "8");
    if (has_modifier(mods, Modifier::Strikethrough))  append_sgr_param(out, first, "9");
}

void emit_style_transition(
    std::string& out,
    Style& active,
    const Style& target,
    ColorSupport support
) {
    if (active == target) {
        return;
    }

    // Reset if any previously-enabled modifier was disabled or any non-default color returned to Default.
    const auto removed_mods = std::to_underlying(active.add_modifiers)
        & ~std::to_underlying(target.add_modifiers);
    const bool need_reset = removed_mods != 0
        || (!active.fg.is_default() && target.fg.is_default())
        || (!active.bg.is_default() && target.bg.is_default())
        || (!active.underline_color.is_default() && target.underline_color.is_default());

    out.append("\x1b[");
    bool first = true;

    if (need_reset) {
        append_sgr_param(out, first, "0");
        append_modifiers_sgr(out, first, target.add_modifiers);
        append_color_sgr(out, first, target.fg, false, support);
        append_color_sgr(out, first, target.bg, true, support);
    } else {
        const auto added_mods = static_cast<Modifier>(
            std::to_underlying(target.add_modifiers) & ~std::to_underlying(active.add_modifiers)
        );
        append_modifiers_sgr(out, first, added_mods);
        if (active.fg != target.fg) {
            append_color_sgr(out, first, target.fg, false, support);
        }
        if (active.bg != target.bg) {
            append_color_sgr(out, first, target.bg, true, support);
        }
    }

    if (first) {
        // Nothing actually changed under current ColorSupport (e.g., ColorSupport::None): unwind "\x1b["
        out.resize(out.size() - 2uz);
    } else {
        out.push_back('m');
    }

    active = target;
}

} // namespace

Viewport DiffRenderer::begin_frame(Size size, Style clear_style, HitMap* hit_map) {
    if (back_.size() != size) {
        back_.resize(size);
        needs_full_redraw_ = true;
    }
    if (front_.size() != size) {
        front_.resize(size);
        needs_full_redraw_ = true;
    }
    back_.clear(clear_style);
    if (hit_map != nullptr) {
        hit_map->clear();
    }
    return Viewport{back_, Rect::from_size(size), hit_map};
}

std::size_t DiffRenderer::build_diff_payload(Capabilities caps) {
    out_buf_.clear();

    const Size sz = back_.size();
    if (sz.empty()) {
        return 0;
    }

    std::size_t cells_updated = 0;
    std::optional<Point> cursor{};
    Style active_style{};
    std::string_view active_link{};
    bool frame_started = false;

    const auto close_active_link = [&]() {
        if (!active_link.empty()) {
            out_buf_.append(format_osc8_close());
            active_link = {};
        }
    };

    const auto start_frame_if_needed = [&]() {
        if (!frame_started) {
            frame_started = true;
            if (caps.synchronized_output) {
                out_buf_.append("\x1b[?2026h");
            }
            if (needs_full_redraw_) {
                out_buf_.append("\x1b[0m");
                active_style = Style{};
            }
        }
    };

    for (std::uint16_t y = 0; y < sz.height; ++y) {
        const auto front_row = front_.row(y);
        const auto back_row = back_.row(y);

        // C++23 std::views::zip + std::views::enumerate for clean diff traversal
        for (const auto&& [x_idx, pair] : std::views::zip(front_row, back_row) | std::views::enumerate) {
            const auto& [front_cell, back_cell] = pair;
            const auto x = static_cast<std::uint16_t>(x_idx);

            if (back_cell.continuation) {
                continue;
            }

            bool dirty = needs_full_redraw_ || !back_.cell_equals(back_cell, front_, front_cell);

            if (!dirty && back_cell.width == 2 && static_cast<std::uint32_t>(x) + 1U < sz.width) {
                const auto next_x = static_cast<std::uint16_t>(x + 1);
                if (!back_.cell_equals(back_row[next_x], front_, front_row[next_x])) {
                    dirty = true;
                }
            }

            if (!dirty) {
                continue;
            }

            start_frame_if_needed();

            if (!cursor || cursor->x != static_cast<std::int16_t>(x) || cursor->y != static_cast<std::int16_t>(y)) {
                close_active_link();
                std::format_to(
                    std::back_inserter(out_buf_),
                    "\x1b[{};{}H",
                    static_cast<std::uint32_t>(origin_row_) + static_cast<std::uint32_t>(y) + 1U,
                    static_cast<std::uint32_t>(x) + 1U
                );
            }

            if (caps.hyperlinks) {
                const std::string_view target_link = back_.cell_link(back_cell);
                if (target_link != active_link) {
                    if (target_link.empty()) {
                        out_buf_.append(format_osc8_close());
                    } else {
                        std::format_to(std::back_inserter(out_buf_), "\x1b]8;;{}\x1b\\", target_link);
                    }
                    active_link = target_link;
                }
            }

            emit_style_transition(out_buf_, active_style, back_cell.style, caps.colors);
            out_buf_.append(back_.cell_symbol(back_cell));

            cursor = Point{
                static_cast<std::int16_t>(x + back_cell.width),
                static_cast<std::int16_t>(y)
            };
            ++cells_updated;
        }
    }

    if (frame_started) {
        close_active_link();
        if (active_style != Style{}) {
            out_buf_.append("\x1b[0m");
        }
        if (caps.synchronized_output) {
            out_buf_.append("\x1b[?2026l");
        }
    }

    return cells_updated;
}

} // namespace chiz

module;

#include <utf8proc.h>

module chiz;

import std;

namespace chiz {

namespace {

[[nodiscard]] constexpr bool is_regional_indicator(std::int32_t cp) noexcept {
    return cp >= 0x1F1E6 && cp <= 0x1F1FF;
}

[[nodiscard]] std::uint8_t compute_cluster_width(
    std::int32_t first_cp,
    bool has_vs16,
    bool has_vs15,
    bool has_zwj,
    int regional_indicators
) noexcept {
    if (regional_indicators >= 2) {
        return 2;
    }
    if (has_zwj) {
        return 2;
    }
    if (has_vs16) {
        return 2;
    }
    if (has_vs15) {
        return 1;
    }
    if (first_cp < 0) {
        return 1;
    }
    const int w = utf8proc_charwidth(first_cp);
    if (w <= 0) {
        return 0;
    }
    return static_cast<std::uint8_t>(std::min(w, 2));
}

} // namespace

std::generator<Grapheme> graphemes(std::string_view utf8) {
    const auto* data = reinterpret_cast<const utf8proc_uint8_t*>(utf8.data());
    const auto total = static_cast<utf8proc_ssize_t>(utf8.size());
    utf8proc_ssize_t pos = 0;

    while (pos < total) {
        utf8proc_int32_t first_cp = 0;
        const utf8proc_ssize_t first_len = utf8proc_iterate(data + pos, total - pos, &first_cp);
        if (first_len <= 0 || first_cp < 0) {
            co_yield Grapheme{utf8.substr(static_cast<std::size_t>(pos), 1uz), 1};
            pos += 1;
            continue;
        }

        const utf8proc_ssize_t cluster_start = pos;
        utf8proc_ssize_t cluster_end = pos + first_len;
        utf8proc_int32_t prev_cp = first_cp;
        utf8proc_int32_t state = 0;

        bool has_vs16 = (first_cp == 0xFE0F);
        bool has_vs15 = (first_cp == 0xFE0E);
        bool has_zwj = (first_cp == 0x200D);
        int regional_indicators = is_regional_indicator(first_cp) ? 1 : 0;

        while (cluster_end < total) {
            utf8proc_int32_t next_cp = 0;
            const utf8proc_ssize_t next_len =
                utf8proc_iterate(data + cluster_end, total - cluster_end, &next_cp);
            if (next_len <= 0 || next_cp < 0) {
                break;
            }
            if (utf8proc_grapheme_break_stateful(prev_cp, next_cp, &state)) {
                break;
            }

            if (next_cp == 0xFE0F) has_vs16 = true;
            if (next_cp == 0xFE0E) has_vs15 = true;
            if (next_cp == 0x200D) has_zwj = true;
            if (is_regional_indicator(next_cp)) ++regional_indicators;

            prev_cp = next_cp;
            cluster_end += next_len;
        }

        const auto width = compute_cluster_width(
            first_cp, has_vs16, has_vs15, has_zwj, regional_indicators
        );
        co_yield Grapheme{
            utf8.substr(
                static_cast<std::size_t>(cluster_start),
                static_cast<std::size_t>(cluster_end - cluster_start)
            ),
            width
        };
        pos = cluster_end;
    }
}

std::size_t display_width(std::string_view utf8) {
    std::size_t total = 0;
    for (const auto& g : graphemes(utf8)) {
        total += g.width;
    }
    return total;
}

std::string_view truncate_to_width(std::string_view utf8, std::size_t max_width) {
    std::size_t used_width = 0;
    std::size_t end_byte = 0;
    for (const auto& g : graphemes(utf8)) {
        if (used_width + g.width > max_width) {
            break;
        }
        used_width += g.width;
        end_byte = static_cast<std::size_t>(g.bytes.data() - utf8.data()) + g.bytes.size();
    }
    return utf8.substr(0, end_byte);
}

} // namespace chiz

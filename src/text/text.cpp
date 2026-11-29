module chiz;

import std;

namespace chiz {

Text Text::from_string(
    std::string_view str,
    Style style,
    Alignment align
) {
    Text result;
    if (str.empty()) {
        return result;
    }
    std::size_t start = 0;
    while (start <= str.size()) {
        const auto nl = str.find('\n', start);
        const auto part = (nl == std::string_view::npos)
            ? str.substr(start)
            : str.substr(start, nl - start);
        result.lines.emplace_back(part, style, align);
        if (nl == std::string_view::npos) {
            break;
        }
        start = nl + 1;
    }
    return result;
}

std::vector<Line> wrap_line(const Line& line, std::uint16_t max_width) {
    std::vector<Line> out;
    if (max_width == 0) {
        return out;
    }

    Line current;
    current.alignment = line.alignment;
    std::size_t current_width = 0;

    const auto append_piece = [&](std::string_view piece, Style style) {
        if (piece.empty()) return;
        if (!current.spans.empty() && current.spans.back().style == style) {
            current.spans.back().content.append(piece);
        } else {
            current.spans.emplace_back(piece, style);
        }
    };

    const auto flush_line = [&]() {
        // Trim trailing spaces introduced before a soft line break so centered/right alignment stays crisp.
        while (!current.spans.empty()) {
            auto& back_str = current.spans.back().content;
            while (!back_str.empty() && (back_str.back() == ' ' || back_str.back() == '\t')) {
                back_str.pop_back();
            }
            if (back_str.empty()) {
                current.spans.pop_back();
            } else {
                break;
            }
        }
        out.push_back(std::move(current));
        current = Line{};
        current.alignment = line.alignment;
        current_width = 0;
    };

    struct StyledGrapheme {
        std::string_view bytes;
        std::uint8_t width;
        Style style;
    };

    std::vector<StyledGrapheme> tokens;
    for (const auto& span : line.spans) {
        for (const auto& g : graphemes(span.content)) {
            tokens.push_back(StyledGrapheme{g.bytes, g.width, span.style});
        }
    }

    std::size_t i = 0;
    while (i < tokens.size()) {
        const bool is_space = (tokens[i].bytes == " " || tokens[i].bytes == "\t");
        std::size_t j = i;
        std::size_t run_width = 0;
        while (j < tokens.size()) {
            const bool tok_space = (tokens[j].bytes == " " || tokens[j].bytes == "\t");
            if (tok_space != is_space) break;
            run_width += tokens[j].width;
            ++j;
        }

        if (is_space) {
            if (current_width == 0 && !out.empty()) {
                i = j;
                continue;
            }
            if (current_width + run_width <= max_width) {
                for (std::size_t k = i; k < j; ++k) {
                    append_piece(tokens[k].bytes, tokens[k].style);
                }
                current_width += run_width;
            } else {
                flush_line();
            }
            i = j;
            continue;
        }

        if (current_width > 0 && current_width + run_width > max_width) {
            flush_line();
        }

        if (run_width <= max_width) {
            for (std::size_t k = i; k < j; ++k) {
                append_piece(tokens[k].bytes, tokens[k].style);
            }
            current_width += run_width;
        } else {
            for (std::size_t k = i; k < j; ++k) {
                if (tokens[k].width > max_width) {
                    continue;
                }
                if (current_width + tokens[k].width > max_width) {
                    flush_line();
                }
                append_piece(tokens[k].bytes, tokens[k].style);
                current_width += tokens[k].width;
            }
        }
        i = j;
    }

    if (!current.spans.empty() || out.empty()) {
        out.push_back(std::move(current));
    }
    return out;
}

} // namespace chiz

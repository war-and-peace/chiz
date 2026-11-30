module chiz;

import std;

namespace chiz {

std::string base64_encode(std::string_view input) {
    static constexpr std::string_view kAlphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string out;
    out.reserve(((input.size() + 2uz) / 3uz) * 4uz);

    std::size_t i = 0;
    while (i + 3uz <= input.size()) {
        const std::uint32_t triple =
            (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i])) << 16U) |
            (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 1uz])) << 8U) |
            static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 2uz]));

        out.push_back(kAlphabet[(triple >> 18U) & 0x3FU]);
        out.push_back(kAlphabet[(triple >> 12U) & 0x3FU]);
        out.push_back(kAlphabet[(triple >> 6U) & 0x3FU]);
        out.push_back(kAlphabet[triple & 0x3FU]);
        i += 3uz;
    }

    const std::size_t rem = input.size() - i;
    if (rem == 1uz) {
        const std::uint32_t v = static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i])) << 16U;
        out.push_back(kAlphabet[(v >> 18U) & 0x3FU]);
        out.push_back(kAlphabet[(v >> 12U) & 0x3FU]);
        out.push_back('=');
        out.push_back('=');
    } else if (rem == 2uz) {
        const std::uint32_t v =
            (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i])) << 16U) |
            (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 1uz])) << 8U);
        out.push_back(kAlphabet[(v >> 18U) & 0x3FU]);
        out.push_back(kAlphabet[(v >> 12U) & 0x3FU]);
        out.push_back(kAlphabet[(v >> 6U) & 0x3FU]);
        out.push_back('=');
    }

    return out;
}

std::string format_osc52_clipboard(std::string_view text, char selection) {
    return std::format("\x1b]52;{};{}\x1b\\", selection, base64_encode(text));
}

std::string format_osc8_open(std::string_view url, std::string_view id) {
    if (id.empty()) {
        return std::format("\x1b]8;;{}\x1b\\", url);
    }
    return std::format("\x1b]8;id={};{}\x1b\\", id, url);
}

std::string format_osc_color_query(std::uint8_t osc_code) {
    return std::format("\x1b]{};?\x1b\\", osc_code);
}

namespace {

[[nodiscard]] std::optional<std::uint8_t> parse_hex_channel(std::string_view sv) noexcept {
    if (sv.empty() || sv.size() > 4uz) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (const char ch : sv) {
        std::uint32_t digit = 0;
        if (ch >= '0' && ch <= '9')      digit = static_cast<std::uint32_t>(ch - '0');
        else if (ch >= 'a' && ch <= 'f') digit = static_cast<std::uint32_t>(10 + (ch - 'a'));
        else if (ch >= 'A' && ch <= 'F') digit = static_cast<std::uint32_t>(10 + (ch - 'A'));
        else return std::nullopt;
        value = (value << 4U) | digit;
    }

    switch (sv.size()) {
        case 1uz: return static_cast<std::uint8_t>((value << 4U) | value);
        case 2uz: return static_cast<std::uint8_t>(value);
        case 3uz: return static_cast<std::uint8_t>(value >> 4U);
        case 4uz: return static_cast<std::uint8_t>(value >> 8U);
        default:  return std::nullopt;
    }
}

[[nodiscard]] double srgb_to_linear(std::uint8_t channel) noexcept {
    const double c = static_cast<double>(channel) / 255.0;
    return (c <= 0.04045) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

} // namespace

std::optional<Color> parse_osc_rgb_spec(std::string_view spec) noexcept {
    if (spec.starts_with("rgb:") || spec.starts_with("RGB:")) {
        spec.remove_prefix(4);
        const auto s1 = spec.find('/');
        if (s1 == std::string_view::npos) return std::nullopt;
        const auto s2 = spec.find('/', s1 + 1uz);
        if (s2 == std::string_view::npos) return std::nullopt;
        if (spec.find('/', s2 + 1uz) != std::string_view::npos) return std::nullopt;

        const auto r = parse_hex_channel(spec.substr(0, s1));
        const auto g = parse_hex_channel(spec.substr(s1 + 1uz, s2 - s1 - 1uz));
        const auto b = parse_hex_channel(spec.substr(s2 + 1uz));
        if (!r || !g || !b) return std::nullopt;
        return Color::rgb(*r, *g, *b);
    }

    if (spec.starts_with('#')) {
        spec.remove_prefix(1);
        if (spec.size() == 6uz) {
            const auto r = parse_hex_channel(spec.substr(0, 2));
            const auto g = parse_hex_channel(spec.substr(2, 2));
            const auto b = parse_hex_channel(spec.substr(4, 2));
            if (r && g && b) return Color::rgb(*r, *g, *b);
        } else if (spec.size() == 12uz) {
            const auto r = parse_hex_channel(spec.substr(0, 4));
            const auto g = parse_hex_channel(spec.substr(4, 4));
            const auto b = parse_hex_channel(spec.substr(8, 4));
            if (r && g && b) return Color::rgb(*r, *g, *b);
        }
    }

    return std::nullopt;
}

double relative_luminance(Color c) noexcept {
    if (c.kind == Color::Kind::Rgb24) {
        return 0.2126 * srgb_to_linear(c.r)
             + 0.7152 * srgb_to_linear(c.g)
             + 0.0722 * srgb_to_linear(c.b);
    }
    if (c.kind == Color::Kind::Ansi16) {
        return (c.r == 7 || c.r == 15) ? 0.9 : 0.1;
    }
    return 0.0;
}

ThemePolarity detect_polarity(Color bg) noexcept {
    return (relative_luminance(bg) >= 0.45) ? ThemePolarity::Light : ThemePolarity::Dark;
}

} // namespace chiz

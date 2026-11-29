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

} // namespace chiz

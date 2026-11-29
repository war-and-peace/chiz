export module chiz:buffer.cell;

import std;
import :core.style;

export namespace chiz {

/// A single terminal grid cell storing an inline UTF-8 grapheme cluster (up to 16 bytes)
/// with overflow storage in the owning Buffer's arena for long ZWJ emoji sequences.
struct Cell {
    static constexpr std::size_t kInlineCapacity = 16uz;

    std::array<char, kInlineCapacity> inline_bytes{' '};
    std::uint32_t overflow_index = 0;
    Style style{};
    std::uint8_t inline_len = 1;
    std::uint8_t width = 1;
    bool continuation = false;
    bool overflow = false;

    constexpr void reset(Style s = {}) noexcept {
        inline_bytes[0] = ' ';
        inline_len = 1;
        overflow_index = 0;
        style = s;
        width = 1;
        continuation = false;
        overflow = false;
    }

    constexpr void set_inline(std::string_view bytes, std::uint8_t cell_width, Style s) noexcept {
        const auto len = std::min(bytes.size(), kInlineCapacity);
        for (std::size_t i = 0; i < len; ++i) {
            inline_bytes[i] = bytes[i];
        }
        inline_len = static_cast<std::uint8_t>(len);
        overflow_index = 0;
        style = s;
        width = cell_width;
        continuation = false;
        overflow = false;
    }

    constexpr void set_overflow(
        std::uint32_t index,
        std::uint8_t cell_width,
        Style s
    ) noexcept {
        inline_len = 0;
        overflow_index = index;
        style = s;
        width = cell_width;
        continuation = false;
        overflow = true;
    }

    constexpr void set_continuation(Style s) noexcept {
        inline_len = 0;
        overflow_index = 0;
        style = s;
        width = 0;
        continuation = true;
        overflow = false;
    }

    [[nodiscard]] std::string_view symbol(std::span<const std::string> arena) const noexcept {
        if (continuation) {
            return {};
        }
        if (overflow) {
            if (overflow_index < arena.size()) {
                return arena[overflow_index];
            }
            return " ";
        }
        return std::string_view{inline_bytes.data(), inline_len};
    }
};

} // namespace chiz

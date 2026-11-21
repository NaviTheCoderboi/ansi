#ifndef ANSI_UTF8_HPP
#define ANSI_UTF8_HPP

#include <cstdint>
#include <string_view>

#include "ansi/sink.hpp"

namespace ansi {

inline constexpr char32_t k_replacement_character = 0xFFFD;

enum class Utf8Status : std::uint8_t {
    Ok,
    Invalid,
    Incomplete,
};

struct Utf8Decoded {
    char32_t cp = 0;
    std::size_t len = 0;
    Utf8Status status = Utf8Status::Ok;

    [[nodiscard]]
    constexpr bool ok() const noexcept {
        return status == Utf8Status::Ok;
    }
};

constexpr Utf8Decoded decode(std::string_view bytes) noexcept {
    if (bytes.empty()) return {0, 0, Utf8Status::Incomplete};

    const auto b0 = static_cast<std::uint8_t>(bytes[0]);
    if (b0 < 0x80) return {b0, 1, Utf8Status::Ok};

    const auto is_continuation = [](std::uint8_t b) {
        return (b & 0xC0) == 0x80;
    };

    if (b0 < 0xC2) return {k_replacement_character, 1, Utf8Status::Invalid};

    if (b0 < 0xE0) {
        if (bytes.size() < 2)
            return {k_replacement_character, 1, Utf8Status::Incomplete};

        const auto b1 = static_cast<std::uint8_t>(bytes[1]);
        if (!is_continuation(b1))
            return {k_replacement_character, 1, Utf8Status::Invalid};

        const char32_t cp =
            (static_cast<char32_t>(b0 & 0x1F) << 6) | (b1 & 0x3F);
        return {cp, 2, Utf8Status::Ok};
    }

    if (b0 < 0xF0) {
        if (bytes.size() < 2)
            return {k_replacement_character, 1, Utf8Status::Incomplete};

        const auto b1 = static_cast<std::uint8_t>(bytes[1]);
        if (!is_continuation(b1))
            return {k_replacement_character, 1, Utf8Status::Invalid};
        if ((b0 == 0xE0 && b1 < 0xA0) || (b0 == 0xED && b1 > 0x9F))
            return {k_replacement_character, 1, Utf8Status::Invalid};

        if (bytes.size() < 3)
            return {k_replacement_character, 2, Utf8Status::Incomplete};

        const auto b2 = static_cast<std::uint8_t>(bytes[2]);
        if (!is_continuation(b2))
            return {k_replacement_character, 2, Utf8Status::Invalid};

        const char32_t cp = (static_cast<char32_t>(b0 & 0x0F) << 12) |
                            (static_cast<char32_t>(b1 & 0x3F) << 6) |
                            (b2 & 0x3F);
        return {cp, 3, Utf8Status::Ok};
    }

    if (b0 < 0xF5) {
        if (bytes.size() < 2)
            return {k_replacement_character, 1, Utf8Status::Incomplete};

        const auto b1 = static_cast<std::uint8_t>(bytes[1]);
        if (!is_continuation(b1))
            return {k_replacement_character, 1, Utf8Status::Invalid};
        if ((b0 == 0xF0 && b1 < 0x90) || (b0 == 0xF4 && b1 > 0x8F))
            return {k_replacement_character, 1, Utf8Status::Invalid};

        if (bytes.size() < 3)
            return {k_replacement_character, 2, Utf8Status::Incomplete};

        const auto b2 = static_cast<std::uint8_t>(bytes[2]);
        if (!is_continuation(b2))
            return {k_replacement_character, 2, Utf8Status::Invalid};

        if (bytes.size() < 4)
            return {k_replacement_character, 3, Utf8Status::Incomplete};

        const auto b3 = static_cast<std::uint8_t>(bytes[3]);
        if (!is_continuation(b3))
            return {k_replacement_character, 3, Utf8Status::Invalid};

        const char32_t cp = (static_cast<char32_t>(b0 & 0x07) << 18) |
                            (static_cast<char32_t>(b1 & 0x3F) << 12) |
                            (static_cast<char32_t>(b2 & 0x3F) << 6) |
                            (b3 & 0x3F);
        return {cp, 4, Utf8Status::Ok};
    }

    return {k_replacement_character, 1, Utf8Status::Invalid};
}

template <Sink S>
bool encode(char32_t cp, S& sink) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        sink.write("\xEF\xBF\xBD");

        return false;
    }

    std::array<char, 4> buffer{};
    std::size_t len = 0;

    if (cp < 0x80) {
        buffer[0] = static_cast<char>(cp);
        len = 1;
    } else if (cp < 0x800) {
        buffer[0] = static_cast<char>(0xC0 | (cp >> 6));
        buffer[1] = static_cast<char>(0x80 | (cp & 0x3F));
        len = 2;
    } else if (cp < 0x10000) {
        buffer[0] = static_cast<char>(0xE0 | (cp >> 12));
        buffer[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        buffer[2] = static_cast<char>(0x80 | (cp & 0x3F));
        len = 3;
    } else {
        buffer[0] = static_cast<char>(0xF0 | (cp >> 18));
        buffer[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        buffer[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        buffer[3] = static_cast<char>(0x80 | (cp & 0x3F));
        len = 4;
    }

    sink.write(std::string_view{buffer.data(), len});

    return true;
}

};  // namespace ansi

#endif  // ANSI_UTF8_HPP
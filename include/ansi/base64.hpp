#ifndef ANSI_BASE64_HPP
#define ANSI_BASE64_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "ansi/sink.hpp"

namespace ansi {

namespace detail {

inline constexpr char kBase64Alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

constexpr int base64_value(unsigned char c) noexcept {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

}  // namespace detail

template <Sink S>
void base64_encode(S& out, std::string_view data) {
    const std::size_t full = data.size() / 3 * 3;
    std::size_t i = 0;

    for (; i < full; i += 3) {
        const auto a = static_cast<unsigned char>(data[i]);
        const auto b = static_cast<unsigned char>(data[i + 1]);
        const auto c = static_cast<unsigned char>(data[i + 2]);

        const char quad[4] = {
            detail::kBase64Alphabet[a >> 2],
            detail::kBase64Alphabet[((a & 0x03) << 4) | (b >> 4)],
            detail::kBase64Alphabet[((b & 0x0F) << 2) | (c >> 6)],
            detail::kBase64Alphabet[c & 0x3F],
        };

        out.write(std::string_view{quad, 4});
    }

    const std::size_t remaining = data.size() - i;

    if (remaining == 1) {
        const auto a = static_cast<unsigned char>(data[i]);
        const char quad[4] = {
            detail::kBase64Alphabet[a >> 2],
            detail::kBase64Alphabet[(a & 0x03) << 4],
            '=',
            '=',
        };

        out.write(std::string_view{quad, 4});
    } else if (remaining == 2) {
        const auto a = static_cast<unsigned char>(data[i]);
        const auto b = static_cast<unsigned char>(data[i + 1]);
        const char quad[4] = {
            detail::kBase64Alphabet[a >> 2],
            detail::kBase64Alphabet[((a & 0x03) << 4) | (b >> 4)],
            detail::kBase64Alphabet[(b & 0x0F) << 2],
            '=',
        };

        out.write(std::string_view{quad, 4});
    }
}

inline std::string base64_encode(std::string_view data) {
    StringSink sink;
    base64_encode(sink, data);

    return sink.buf;
}

inline std::optional<std::string> base64_decode(std::string_view text) {
    if (text.size() % 4 != 0) return std::nullopt;

    std::size_t padding = 0;

    if (text.size() >= 2 && text.ends_with("=="))
        padding = 2;
    else if (text.size() >= 1 && text.ends_with("="))
        padding = 1;

    const std::size_t data_end = text.size() - padding;

    for (std::size_t i = 0; i < data_end; ++i) {
        if (detail::base64_value(static_cast<unsigned char>(text[i])) < 0)
            return std::nullopt;
    }

    for (std::size_t i = data_end; i < text.size(); ++i) {
        if (text[i] != '=') return std::nullopt;
    }

    std::string out;
    out.reserve(text.size() / 4 * 3);

    for (std::size_t i = 0; i < text.size(); i += 4) {
        const bool last = i + 4 == text.size();
        const int a = detail::base64_value(static_cast<unsigned char>(text[i]));
        const int b =
            detail::base64_value(static_cast<unsigned char>(text[i + 1]));
        const bool c_pad = text[i + 2] == '=';
        const bool d_pad = text[i + 3] == '=';
        const int c =
            c_pad
                ? 0
                : detail::base64_value(static_cast<unsigned char>(text[i + 2]));
        const int d =
            d_pad
                ? 0
                : detail::base64_value(static_cast<unsigned char>(text[i + 3]));

        if (a < 0 || b < 0 || c < 0 || d < 0) return std::nullopt;
        if (c_pad && !d_pad) return std::nullopt;
        if ((c_pad || d_pad) && !last) return std::nullopt;

        out.push_back(static_cast<char>((a << 2) | (b >> 4)));

        if (!c_pad) {
            out.push_back(static_cast<char>(((b & 0x0F) << 4) | (c >> 2)));

            if (!d_pad) {
                out.push_back(static_cast<char>(((c & 0x03) << 6) | d));
            } else if ((c & 0x03) != 0) {
                return std::nullopt;
            }
        } else if ((b & 0x0F) != 0) {
            return std::nullopt;
        }
    }

    return out;
}

template <Sink S>
bool base64_decode(S& out, std::string_view text) {
    const auto decoded = base64_decode(text);
    if (!decoded) return false;

    out.write(*decoded);

    return true;
}

}  // namespace ansi

#endif  // ANSI_BASE64_HPP

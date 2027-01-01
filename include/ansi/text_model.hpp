#ifndef ANSI_TEXT_MODEL_HPP
#define ANSI_TEXT_MODEL_HPP

#include <cstddef>
#include <string_view>

#include "ansi/grapheme.hpp"
#include "ansi/unicode_tables.hpp"
#include "ansi/utf8.hpp"
#include "ansi/width.hpp"

namespace ansi {

enum class TextModel { Codepoint, Grapheme };

struct Unit {
    std::size_t bytes;
    int width;
};

namespace detail {

inline bool is_control_codepoint(char32_t cp) noexcept {
    const auto gcb = grapheme_break(cp);

    return gcb == GraphemeBreak::Control || gcb == GraphemeBreak::CR ||
           gcb == GraphemeBreak::LF;
}

inline int codepoint_width(char32_t cp) noexcept {
    if (grapheme_break(cp) == GraphemeBreak::RegionalIndicator) return 1;

    return cp_width(cp);
}

}  // namespace detail

inline Unit next_unit(TextModel model, std::string_view text) noexcept {
    if (text.empty()) return {0, 0};

    if (model == TextModel::Grapheme) {
        const std::size_t len = next_grapheme(text);
        if (len == 0) return {0, 0};

        return {len, grapheme_width(text.substr(0, len))};
    }

    // Codepoint: collect leading zero-width code points so the draw layer can
    // drop them as one zero-width unit. Controls stay separate for put_text.
    std::size_t offset = 0;
    while (offset < text.size()) {
        const Utf8Decoded decoded = decode(text.substr(offset));
        if (decoded.len == 0) break;

        if (detail::is_control_codepoint(decoded.cp)) {
            if (offset > 0) return {offset, 0};

            return {decoded.len, 0};
        }

        const int width = detail::codepoint_width(decoded.cp);
        if (width <= 0) {
            offset += decoded.len;
            continue;
        }

        if (offset > 0) return {offset, 0};

        const std::size_t start = offset;
        offset += decoded.len;

        // Zero-width code points after a base attach to it: the terminal
        // advances the cursor once for the whole group.
        while (offset < text.size()) {
            const Utf8Decoded next = decode(text.substr(offset));
            if (next.len == 0) break;
            if (detail::is_control_codepoint(next.cp)) break;
            if (cp_width(next.cp) != 0) break;

            offset += next.len;
        }

        return {offset - start, width};
    }

    return {offset, 0};
}

namespace detail {

inline int text_width(TextModel model, std::string_view text) noexcept {
    int total = 0;
    std::size_t offset = 0;

    while (offset < text.size()) {
        const Unit unit = next_unit(model, text.substr(offset));
        if (unit.bytes == 0) break;

        total += unit.width;
        offset += unit.bytes;
    }

    return total;
}

}  // namespace detail

}  // namespace ansi

#endif  // ANSI_TEXT_MODEL_HPP

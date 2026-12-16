#ifndef ANSI_WIDTH_HPP
#define ANSI_WIDTH_HPP

#include <cstddef>
#include <string_view>

#include "ansi/grapheme.hpp"
#include "ansi/unicode_tables.hpp"
#include "ansi/utf8.hpp"

namespace ansi {

struct WidthOptions {
    bool ambiguous_wide = false;
    // for fking old terminals
    bool grapheme_clustering = true;
};

constexpr int cp_width(char32_t cp, WidthOptions options = {}) noexcept {
    const auto gcb = grapheme_break(cp);

    if (gcb == GraphemeBreak::Control || gcb == GraphemeBreak::CR ||
        gcb == GraphemeBreak::LF || gcb == GraphemeBreak::Extend ||
        gcb == GraphemeBreak::ZWJ || gcb == GraphemeBreak::Prepend ||
        gcb == GraphemeBreak::SpacingMark)
        return 0;

    if (is_emoji_presentation(cp)) return 2;

    const auto eaw = east_asian_width(cp);
    if (eaw == EastAsianWidth::Wide || eaw == EastAsianWidth::Fullwidth)
        return 2;
    if (eaw == EastAsianWidth::Ambiguous && options.ambiguous_wide) return 2;

    return 1;
}

inline int grapheme_width(std::string_view cluster,
                          WidthOptions options = {}) noexcept {
    if (cluster.empty()) return 0;

    if (!options.grapheme_clustering) {
        int total = 0;
        std::size_t offset = 0;

        while (offset < cluster.size()) {
            const auto next = decode(cluster.substr(offset));

            if (next.len == 0) break;

            total += cp_width(next.cp, options);
            offset += next.len;
        }

        return total;
    }

    char32_t base = 0;
    std::size_t offset = 0;

    while (offset < cluster.size()) {
        const auto next = decode(cluster.substr(offset));

        if (next.len == 0) break;

        offset += next.len;

        if (cp_width(next.cp, options) != 0) {
            base = next.cp;

            break;
        }
    }

    if (base == 0) return 0;

    int width = cp_width(base, options);
    std::size_t ri_count =
        grapheme_break(base) == GraphemeBreak::RegionalIndicator ? 1 : 0;
    char32_t selector = 0;
    bool keycap = false;

    while (offset < cluster.size()) {
        const auto next = decode(cluster.substr(offset));

        if (next.len == 0) break;

        if (next.cp == 0xFE0E || next.cp == 0xFE0F) selector = next.cp;

        if (next.cp == 0x20E3) keycap = true;

        if (grapheme_break(next.cp) == GraphemeBreak::RegionalIndicator)
            ++ri_count;

        offset += next.len;
    }

    const bool emoji_base = is_extended_pictographic(base) || keycap;

    if (selector != 0 && emoji_base) width = selector == 0xFE0F ? 2 : 1;

    if (ri_count == 2) width = 2;

    return width;
}

inline int string_width(std::string_view text,
                        WidthOptions options = {}) noexcept {
    int total = 0;
    std::size_t offset = 0;

    while (offset < text.size()) {
        const auto len = next_grapheme(text.substr(offset));
        if (len == 0) break;

        total += grapheme_width(text.substr(offset, len), options);
        offset += len;
    }

    return total;
}

};  // namespace ansi

#endif  // ANSI_WIDTH_HPP
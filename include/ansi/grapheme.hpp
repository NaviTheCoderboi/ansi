#ifndef ANSI_GRAPHEME_HPP
#define ANSI_GRAPHEME_HPP

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>

#include "ansi/unicode_tables.hpp"
#include "ansi/utf8.hpp"

namespace ansi {

namespace detail {

inline constexpr std::uint8_t k_emoji_base = 1;
inline constexpr std::uint8_t k_emoji_zwj = 2;

struct GraphemeBreakState {
    GraphemeBreak prev = GraphemeBreak::Other;
    std::uint8_t ri_parity = 0;
    std::uint8_t emoji = 0;
    bool incb_linker = false;
};

constexpr GraphemeBreakState start_state(char32_t cp) noexcept {
    GraphemeBreakState state{};

    state.prev = grapheme_break(cp);
    state.ri_parity = state.prev == GraphemeBreak::RegionalIndicator ? 1 : 0;
    state.emoji = is_extended_pictographic(cp) ? k_emoji_base : 0;
    state.incb_linker = indic_conjunct_break(cp) == IndicConjunctBreak::Linker;

    return state;
}

constexpr bool is_break_before(const GraphemeBreakState& state,
                               char32_t cp) noexcept {
    const auto prev = state.prev;
    const auto cur = grapheme_break(cp);

    if (prev == GraphemeBreak::CR && cur == GraphemeBreak::LF) return false;

    if (prev == GraphemeBreak::Control || prev == GraphemeBreak::CR ||
        prev == GraphemeBreak::LF)
        return true;

    if (cur == GraphemeBreak::Control || cur == GraphemeBreak::CR ||
        cur == GraphemeBreak::LF)
        return true;

    if (prev == GraphemeBreak::L &&
        (cur == GraphemeBreak::L || cur == GraphemeBreak::V ||
         cur == GraphemeBreak::LV || cur == GraphemeBreak::LVT))
        return false;

    if ((prev == GraphemeBreak::LV || prev == GraphemeBreak::V) &&
        (cur == GraphemeBreak::V || cur == GraphemeBreak::T))
        return false;

    if ((prev == GraphemeBreak::LVT || prev == GraphemeBreak::T) &&
        cur == GraphemeBreak::T)
        return false;

    if (cur == GraphemeBreak::Extend || cur == GraphemeBreak::ZWJ) return false;

    if (cur == GraphemeBreak::SpacingMark) return false;

    if (prev == GraphemeBreak::Prepend) return false;

    if (state.incb_linker &&
        indic_conjunct_break(cp) == IndicConjunctBreak::Consonant)
        return false;

    if (state.emoji == k_emoji_zwj && is_extended_pictographic(cp))
        return false;

    if (prev == GraphemeBreak::RegionalIndicator &&
        cur == GraphemeBreak::RegionalIndicator && state.ri_parity != 0)
        return false;

    return true;
}

constexpr void advance_state(GraphemeBreakState& state, char32_t cp) noexcept {
    const auto prop = grapheme_break(cp);
    const auto incb = indic_conjunct_break(cp);

    if (is_extended_pictographic(cp)) {
        state.emoji = k_emoji_base;
    } else if (state.emoji == k_emoji_base && prop == GraphemeBreak::Extend) {
        state.emoji = k_emoji_base;
    } else if (state.emoji == k_emoji_base && prop == GraphemeBreak::ZWJ) {
        state.emoji = k_emoji_zwj;
    } else {
        state.emoji = 0;
    }

    if (prop == GraphemeBreak::RegionalIndicator) {
        state.ri_parity = state.prev == GraphemeBreak::RegionalIndicator
                              ? static_cast<std::uint8_t>(state.ri_parity ^ 1)
                              : 1;
    } else {
        state.ri_parity = 0;
    }

    if (incb == IndicConjunctBreak::Linker) {
        state.incb_linker = true;
    } else if (incb != IndicConjunctBreak::Extend) {
        state.incb_linker = false;
    }

    state.prev = prop;
}

}  // namespace detail

inline std::size_t next_grapheme(std::string_view text) noexcept {
    if (text.empty()) return 0;

    const auto first = decode(text);
    if (first.len == 0) return 0;

    auto state = detail::start_state(first.cp);
    std::size_t offset = first.len;

    while (offset < text.size()) {
        const auto next = decode(text.substr(offset));

        if (next.len == 0) break;

        if (detail::is_break_before(state, next.cp)) break;

        offset += next.len;
        detail::advance_state(state, next.cp);
    }

    return offset;
}

inline std::size_t prev_grapheme(std::string_view text) noexcept {
    if (text.empty()) return 0;

    std::size_t offset = 0;
    std::size_t last = 0;

    while (offset < text.size()) {
        last = offset;

        const std::size_t len = next_grapheme(text.substr(offset));

        if (len == 0) break;

        offset += len;
    }

    return text.size() - last;
}

class GraphemeIterator {
   public:
    using value_type = std::string_view;
    using difference_type = std::ptrdiff_t;
    using iterator_category = std::forward_iterator_tag;

    GraphemeIterator() = default;

    explicit GraphemeIterator(std::string_view text) : rest_(text) {}

    [[nodiscard]]
    std::string_view operator*() const noexcept {
        return rest_.substr(0, next_grapheme(rest_));
    }

    GraphemeIterator& operator++() {
        rest_.remove_prefix(next_grapheme(rest_));

        return *this;
    }

    GraphemeIterator operator++(int) {
        auto copy = *this;
        ++*this;

        return copy;
    }

    friend bool operator==(const GraphemeIterator&,
                           const GraphemeIterator&) = default;

   private:
    std::string_view rest_{};
};

class GraphemeRange {
   public:
    explicit constexpr GraphemeRange(std::string_view text) : text_(text) {}

    [[nodiscard]]
    constexpr GraphemeIterator begin() const noexcept {
        return GraphemeIterator{text_};
    }

    [[nodiscard]]
    constexpr GraphemeIterator end() const noexcept {
        return GraphemeIterator{};
    }

   private:
    std::string_view text_;
};

inline constexpr GraphemeRange graphemes(std::string_view text) noexcept {
    return GraphemeRange{text};
}

}  // namespace ansi

#endif  // ANSI_GRAPHEME_HPP
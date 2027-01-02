#ifndef ANSI_STYLE_HPP
#define ANSI_STYLE_HPP

#include <cstdint>

#include "ansi/color.hpp"

namespace ansi {

enum class Attr : std::uint16_t {
    None = 0,
    Bold = 1 << 0,
    Faint = 1 << 1,
    Italic = 1 << 2,
    Blink = 1 << 3,
    Reverse = 1 << 4,
    Conceal = 1 << 5,
    Strike = 1 << 6
};

constexpr Attr operator|(Attr a, Attr b) noexcept {
    return static_cast<Attr>(static_cast<std::uint16_t>(a) |
                             static_cast<std::uint16_t>(b));
}

constexpr Attr operator&(Attr a, Attr b) noexcept {
    return static_cast<Attr>(static_cast<std::uint16_t>(a) &
                             static_cast<std::uint16_t>(b));
}

constexpr Attr operator~(Attr a) noexcept {
    return static_cast<Attr>(~static_cast<std::uint16_t>(a));
}

constexpr Attr& operator|=(Attr& a, Attr b) noexcept { return a = a | b; }

constexpr Attr& operator&=(Attr& a, Attr b) noexcept { return a = a & b; }

constexpr bool has(Attr attrs, Attr attr) noexcept {
    return (attrs & attr) != Attr::None;
}

enum class UnderlineStyle : std::uint8_t {
    None,
    Single,
    Double,
    Curly,
    Dotted,
    Dashed
};

struct Style {
    Attr attrs = Attr::None;
    UnderlineStyle underline = UnderlineStyle::None;

    Color fg{};
    Color bg{};
    Color underline_color{};

    friend constexpr bool operator==(const Style&,
                                     const Style&) noexcept = default;
};

// Layers `top` over `base` for nested styled text (for example SGR inside an
// already styled string). A field explicitly set in `top` wins, a field left
// at its default falls back to `base`, and attributes are the union of both.
// An inner style therefore cannot switch off an attribute (such as bold) set
// by the outer style.
inline constexpr Style layer(const Style& base, const Style& top) noexcept {
    Style out = base;

    out.attrs = base.attrs | top.attrs;

    if (top.underline != UnderlineStyle::None) out.underline = top.underline;

    if (top.fg.kind != Color::Kind::Default) out.fg = top.fg;

    if (top.bg.kind != Color::Kind::Default) out.bg = top.bg;

    if (top.underline_color.kind != Color::Kind::Default)
        out.underline_color = top.underline_color;

    return out;
}

}  // namespace ansi

#endif
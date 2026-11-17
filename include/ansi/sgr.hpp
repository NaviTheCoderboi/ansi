#ifndef ANSI_SGR_HPP
#define ANSI_SGR_HPP

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>

#include "sink.hpp"
#include "style.hpp"

namespace ansi {
namespace detail {

struct Params {
    struct Item {
        std::uint16_t value;
        char separator;
    };

    std::array<Item, 32> items{};
    std::size_t size = 0;

    constexpr void add(std::uint16_t value, char separator = ';') noexcept {
        if (size < items.size()) items[size++] = {value, separator};
    }
};

inline void add_color(Params& p, Color c, char target) {
    const std::uint16_t base = target == 'f' ? 38 : target == 'b' ? 48 : 58;
    const std::uint16_t default_code = target == 'f'   ? 39
                                       : target == 'b' ? 49
                                                       : 59;

    if (c.kind == Color::Kind::Default) {
        p.add(default_code);
        return;
    }

    if (c.kind == Color::Kind::Rgb) {
        p.add(base);
        p.add(2);
        p.add(c.r);
        p.add(c.g);
        p.add(c.b);
        return;
    }

    if (c.basic && target != 'u') {
        const auto n = c.index;

        if (n < 8)
            p.add((target == 'f' ? 30 : 40) + n);
        else
            p.add((target == 'f' ? 90 : 100) + n - 8);

        return;
    }

    p.add(base);
    p.add(5);
    p.add(c.index);
}

inline void add_underline(Params& p, UnderlineStyle u) {
    switch (u) {
        case UnderlineStyle::None:
            break;
        case UnderlineStyle::Single:
            p.add(4);
            break;
        case UnderlineStyle::Double:
            p.add(4);
            p.add(2, ':');
            break;
        case UnderlineStyle::Curly:
            p.add(4);
            p.add(3, ':');
            break;
        case UnderlineStyle::Dotted:
            p.add(4);
            p.add(4, ':');
            break;
        case UnderlineStyle::Dashed:
            p.add(4);
            p.add(5, ':');
            break;
    }
}

inline void add_full_style(Params& p, const Style& s) {
    p.add(0);

    if (has(s.attrs, Attr::Bold)) p.add(1);
    if (has(s.attrs, Attr::Faint)) p.add(2);
    if (has(s.attrs, Attr::Italic)) p.add(3);
    if (has(s.attrs, Attr::Blink)) p.add(5);
    if (has(s.attrs, Attr::Reverse)) p.add(7);
    if (has(s.attrs, Attr::Conceal)) p.add(8);
    if (has(s.attrs, Attr::Strike)) p.add(9);

    add_underline(p, s.underline);

    if (s.fg.kind != Color::Kind::Default) add_color(p, s.fg, 'f');

    if (s.bg.kind != Color::Kind::Default) add_color(p, s.bg, 'b');

    if (s.underline_color.kind != Color::Kind::Default)
        add_color(p, s.underline_color, 'u');
}

inline void add_diff(Params& p, const Style& from, const Style& to) {
    const auto old = from.attrs;
    const auto now = to.attrs;

    constexpr Attr bf = Attr::Bold | Attr::Faint;

    const Attr old_bf = old & bf;
    const Attr new_bf = now & bf;

    if (old_bf != new_bf) {
        if ((old_bf & ~new_bf) != Attr::None) {
            p.add(22);

            if (has(new_bf, Attr::Bold)) p.add(1);
            if (has(new_bf, Attr::Faint)) p.add(2);
        } else {
            if (has(new_bf, Attr::Bold)) p.add(1);
            if (has(new_bf, Attr::Faint)) p.add(2);
        }
    }

    struct AttrCode {
        Attr attr;
        std::uint16_t on;
        std::uint16_t off;
    };

    constexpr AttrCode codes[] = {{Attr::Italic, 3, 23},
                                  {Attr::Blink, 5, 25},
                                  {Attr::Reverse, 7, 27},
                                  {Attr::Conceal, 8, 28},
                                  {Attr::Strike, 9, 29}};

    for (const auto& c : codes) {
        const bool was = has(old, c.attr);
        const bool is = has(now, c.attr);

        if (was != is) p.add(is ? c.on : c.off);
    }

    if (from.underline != to.underline) {
        if (to.underline == UnderlineStyle::None)
            p.add(24);
        else
            add_underline(p, to.underline);
    }

    if (from.fg != to.fg) add_color(p, to.fg, 'f');

    if (from.bg != to.bg) add_color(p, to.bg, 'b');

    if (from.underline_color != to.underline_color)
        add_color(p, to.underline_color, 'u');
}

template <Sink S>
void emit_params(S& out, const Params& p) {
    out.write("\x1b[");

    char buffer[16];

    for (std::size_t i = 0; i < p.size; ++i) {
        if (i != 0) out.write({&p.items[i].separator, 1});

        auto [end, ec] =
            std::to_chars(buffer, buffer + sizeof(buffer), p.items[i].value);

        if (ec == std::errc{})
            out.write({buffer, static_cast<std::size_t>(end - buffer)});
    }

    out.write("m");
}

}  // namespace detail

template <Sink S>
void sgr(S& out, const Style& style) {
    detail::Params p;
    detail::add_full_style(p, style);
    detail::emit_params(out, p);
}

template <Sink S>
void sgr_diff(S& out, const Style& from, const Style& to) {
    if (from == to) return;

    detail::Params diff;
    detail::Params full;

    detail::add_diff(diff, from, to);
    detail::add_full_style(full, to);

    detail::emit_params(out, diff.size > full.size ? full : diff);
}

}  // namespace ansi

#endif
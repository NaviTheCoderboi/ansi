#include <catch2/catch_test_macros.hpp>

#include "ansi/style.hpp"

using namespace ansi;

TEST_CASE("Attribute bitwise operators") {
    const Attr a = Attr::Bold | Attr::Italic | Attr::Strike;

    REQUIRE(has(a, Attr::Bold));
    REQUIRE(has(a, Attr::Italic));
    REQUIRE(has(a, Attr::Strike));
    REQUIRE_FALSE(has(a, Attr::Faint));

    const Attr b = a & ~Attr::Italic;

    REQUIRE(has(b, Attr::Bold));
    REQUIRE_FALSE(has(b, Attr::Italic));
    REQUIRE(has(b, Attr::Strike));
}

TEST_CASE("Style equality") {
    Style a;
    Style b;

    REQUIRE(a == b);

    a.attrs |= Attr::Bold;
    REQUIRE_FALSE(a == b);

    b.attrs |= Attr::Bold;
    REQUIRE(a == b);

    a.underline = UnderlineStyle::Curly;
    REQUIRE_FALSE(a == b);

    b.underline = UnderlineStyle::Curly;
    REQUIRE(a == b);

    a.fg = colors::red;
    REQUIRE_FALSE(a == b);
}

TEST_CASE("Style layer") {
    // Fields left at their default in the top style fall back to the base.
    Style base;
    base.attrs = Attr::Bold;
    base.underline = UnderlineStyle::Single;
    base.fg = Color::rgb(1, 2, 3);
    base.bg = Color::indexed(200);
    base.underline_color = colors::red;

    REQUIRE(layer(base, Style{}) == base);

    // Fields explicitly set in the top style win.
    Style top;
    top.attrs = Attr::Italic;
    top.underline = UnderlineStyle::Curly;
    top.fg = colors::blue;
    top.bg = Color::rgb(7, 8, 9);
    top.underline_color = colors::green;

    Style expected;
    expected.attrs = Attr::Bold | Attr::Italic;
    expected.underline = UnderlineStyle::Curly;
    expected.fg = top.fg;
    expected.bg = top.bg;
    expected.underline_color = top.underline_color;

    REQUIRE(layer(base, top) == expected);

    // Attributes are a union: an inner style cannot switch off an outer
    // attribute, and an empty top keeps every base field.
    Style only_italic;
    only_italic.attrs = Attr::Italic;

    Style union_expected = base;
    union_expected.attrs = Attr::Bold | Attr::Italic;
    REQUIRE(layer(base, only_italic) == union_expected);
    REQUIRE(has(layer(base, only_italic).attrs, Attr::Bold));
    REQUIRE(has(layer(base, only_italic).attrs, Attr::Italic));

    // Layering over an empty base is just the top style.
    REQUIRE(layer(Style{}, top) == top);

    // Each field falls back independently.
    Style only_bg;
    only_bg.bg = colors::blue;

    Style bg_expected = base;
    bg_expected.bg = colors::blue;
    REQUIRE(layer(base, only_bg) == bg_expected);
}
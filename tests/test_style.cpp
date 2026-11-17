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
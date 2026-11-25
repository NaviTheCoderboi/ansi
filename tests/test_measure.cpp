#include <catch2/catch_test_macros.hpp>

#include "ansi/measure.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("width ignores escape sequences", "[measure]") {
    REQUIRE(width("") == 0);
    REQUIRE(width("hello") == 5);
    REQUIRE(width("\x1b[31mhello\x1b[0m") == 5);
    REQUIRE(width("ab\x1b[1;4:3mcd\x1b[0mef") == 6);
    REQUIRE(width("\x1b]8;;https://example.test\x1b\\link\x1b]8;;\x1b\\") == 4);
}

TEST_CASE("width counts graphemes, not code points", "[measure]") {
    REQUIRE(width(text_test::utf8({0x65, 0x0301})) == 1);
    REQUIRE(width(text_test::utf8({0x4E2D, 0x4E2D})) == 4);
    REQUIRE(width(text_test::utf8({0x1F1E6, 0x1F1E7})) == 2);
    REQUIRE(width(text_test::utf8({0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467,
                                   0x200D, 0x1F466})) == 2);
}

TEST_CASE("width policy for layout controls", "[measure]") {
    REQUIRE(width("a\nb") == 2);
    REQUIRE(width("a\tb") == 2);
    REQUIRE(width("a\n\tb") == 2);

    REQUIRE(width("a\rb") == 2);
}

TEST_CASE("width concatenates printable runs before segmenting", "[measure]") {
    const auto text = std::string{"e\x1b[31m"} + "\xCC\x81" + "\x1b[0m";
    REQUIRE(width(text) == 1);
}

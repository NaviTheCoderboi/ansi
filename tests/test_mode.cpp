#include <catch2/catch_test_macros.hpp>

#include "ansi/mode.hpp"

using namespace ansi;

TEST_CASE("Alternate screen", "[mode]") {
    StringSink s;

    alt_screen(s, true);
    REQUIRE(s.buf == "\x1b[?1049h");

    s.buf.clear();

    alt_screen(s, false);
    REQUIRE(s.buf == "\x1b[?1049l");
}

TEST_CASE("Cursor visibility", "[mode]") {
    StringSink s;

    cursor_visible(s, true);
    REQUIRE(s.buf == "\x1b[?25h");

    s.buf.clear();

    cursor_visible(s, false);
    REQUIRE(s.buf == "\x1b[?25l");
}
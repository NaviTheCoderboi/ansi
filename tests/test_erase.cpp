#include <catch2/catch_test_macros.hpp>

#include "ansi/erase.hpp"

using namespace ansi;

TEST_CASE("Erase display", "[erase]") {
    StringSink s;

    SECTION("To end") {
        erase_display(s, EraseMode::ToEnd);
        REQUIRE(s.buf == "\x1b[0J");
    }

    SECTION("To start") {
        erase_display(s, EraseMode::ToStart);
        REQUIRE(s.buf == "\x1b[1J");
    }

    SECTION("Entire display") {
        erase_display(s, EraseMode::All);
        REQUIRE(s.buf == "\x1b[2J");
    }
}

TEST_CASE("Erase line", "[erase]") {
    StringSink s;

    SECTION("To end") {
        erase_line(s, EraseMode::ToEnd);
        REQUIRE(s.buf == "\x1b[0K");
    }

    SECTION("To start") {
        erase_line(s, EraseMode::ToStart);
        REQUIRE(s.buf == "\x1b[1K");
    }

    SECTION("Entire line") {
        erase_line(s, EraseMode::All);
        REQUIRE(s.buf == "\x1b[2K");
    }
}
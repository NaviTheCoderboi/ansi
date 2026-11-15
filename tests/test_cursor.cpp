#include <catch2/catch_test_macros.hpp>

#include "ansi/cursor.hpp"

using namespace ansi;

TEST_CASE("Cursor movement", "[cursor]") {
    StringSink s;

    SECTION("Move up") {
        cursor_up(s);
        REQUIRE(s.buf == "\x1b[A");

        s.buf.clear();
        cursor_up(s, 5);
        REQUIRE(s.buf == "\x1b[5A");
    }

    SECTION("Move down") {
        cursor_down(s);
        REQUIRE(s.buf == "\x1b[B");

        s.buf.clear();
        cursor_down(s, 5);
        REQUIRE(s.buf == "\x1b[5B");
    }

    SECTION("Move forward") {
        cursor_forward(s);
        REQUIRE(s.buf == "\x1b[C");

        s.buf.clear();
        cursor_forward(s, 5);
        REQUIRE(s.buf == "\x1b[5C");
    }

    SECTION("Move backward") {
        cursor_back(s);
        REQUIRE(s.buf == "\x1b[D");

        s.buf.clear();
        cursor_back(s, 5);
        REQUIRE(s.buf == "\x1b[5D");
    }
}

TEST_CASE("Cursor movement edge cases", "[cursor]") {
    StringSink s;

    SECTION("Zero movement emits nothing") {
        cursor_up(s, 0);
        cursor_down(s, 0);
        cursor_forward(s, 0);
        cursor_back(s, 0);

        REQUIRE(s.buf.empty());
    }

    SECTION("Large movement") {
        cursor_up(s, 100000);
        REQUIRE(s.buf == "\x1b[100000A");
    }

    SECTION("Movement by one omits parameter") {
        cursor_up(s, 1);
        REQUIRE(s.buf == "\x1b[A");
    }
}

TEST_CASE("Absolute cursor positioning", "[cursor]") {
    StringSink s;

    SECTION("Origin") {
        cursor_to(s, 0, 0);
        REQUIRE(s.buf == "\x1b[1;1H");
    }

    SECTION("Arbitrary position") {
        cursor_to(s, 4, 9);
        REQUIRE(s.buf == "\x1b[5;10H");
    }

    SECTION("Large coordinates") {
        cursor_to(s, 999, 1999);
        REQUIRE(s.buf == "\x1b[1000;2000H");
    }
}

TEST_CASE("Absolute cursor column", "[cursor]") {
    StringSink s;

    cursor_column(s, 0);
    REQUIRE(s.buf == "\x1b[1G");

    s.buf.clear();

    cursor_column(s, 9);
    REQUIRE(s.buf == "\x1b[10G");
}

TEST_CASE("Cursor home", "[cursor]") {
    StringSink s;

    cursor_home(s);

    REQUIRE(s.buf == "\x1b[H");
}
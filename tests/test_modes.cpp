#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

#include "ansi/mode.hpp"
#include "ansi/sink.hpp"

using namespace ansi;

TEST_CASE("Private mode helpers", "[modes]") {
    StringSink sink;

    focus_events(sink, true);
    REQUIRE(sink.buf == "\x1b[?1004h");

    sink.buf.clear();
    focus_events(sink, false);
    REQUIRE(sink.buf == "\x1b[?1004l");

    sink.buf.clear();
    synchronized_output(sink, true);
    REQUIRE(sink.buf == "\x1b[?2026h");

    sink.buf.clear();
    grapheme_clustering(sink, true);
    REQUIRE(sink.buf == "\x1b[?2027h");

    sink.buf.clear();
    application_cursor_keys(sink, true);
    REQUIRE(sink.buf == "\x1b[?1h");

    sink.buf.clear();
    line_wrap(sink, false);
    REQUIRE(sink.buf == "\x1b[?7l");

    sink.buf.clear();
    mouse_sgr(sink, true);
    REQUIRE(sink.buf == "\x1b[?1006h");

    sink.buf.clear();
    mouse_utf8(sink, true);
    REQUIRE(sink.buf == "\x1b[?1005h");
}

TEST_CASE("Application keypad uses ESC = and ESC >", "[modes]") {
    StringSink sink;

    application_keypad(sink, true);
    REQUIRE(sink.buf == "\x1b=");

    sink.buf.clear();
    application_keypad(sink, false);
    REQUIRE(sink.buf == "\x1b>");
}

TEST_CASE("Mouse modes disable the other tracking modes", "[modes]") {
    StringSink sink;

    mouse(sink, MouseMode::Click);
    REQUIRE(sink.buf == "\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1000h");

    sink.buf.clear();
    mouse(sink, MouseMode::Drag);
    REQUIRE(sink.buf == "\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1002h");

    sink.buf.clear();
    mouse(sink, MouseMode::Motion);
    REQUIRE(sink.buf == "\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1003h");

    sink.buf.clear();
    mouse(sink, MouseMode::Off);
    REQUIRE(sink.buf == "\x1b[?1000l\x1b[?1002l\x1b[?1003l");
}

TEST_CASE("ModeGuard restores in reverse order", "[modes]") {
    StringSink sink;

    {
        ModeGuard guard{sink};

        guard.alt_screen(true);
        guard.bracketed_paste(true);
        guard.mouse_sgr(true);
    }

    REQUIRE(sink.buf ==
            "\x1b[?1049h\x1b[?2004h\x1b[?1006h"
            "\x1b[?1006l\x1b[?2004l\x1b[?1049l");
}

TEST_CASE("ModeGuard records the inverse of the latest action", "[modes]") {
    StringSink sink;

    {
        ModeGuard guard{sink};

        guard.alt_screen(true);
        guard.alt_screen(false);
        guard.cursor_visible(false);
    }

    REQUIRE(sink.buf ==
            "\x1b[?1049h\x1b[?1049l\x1b[?25l"
            "\x1b[?25h\x1b[?1049h");
}

TEST_CASE("ModeGuard leaves mouse tracking off", "[modes]") {
    StringSink sink;

    {
        ModeGuard guard{sink};
        guard.mouse(MouseMode::Drag);
    }

    REQUIRE(sink.buf ==
            "\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1002h"
            "\x1b[?1003l\x1b[?1002l\x1b[?1000l");
}

TEST_CASE("ModeGuard restores only once and supports move", "[modes]") {
    StringSink sink;

    {
        ModeGuard first{sink};
        first.bracketed_paste(true);

        ModeGuard second{std::move(first)};
        second.focus_events(true);
    }

    REQUIRE(sink.buf ==
            "\x1b[?2004h\x1b[?1004h"
            "\x1b[?1004l\x1b[?2004l");

    sink.buf.clear();

    {
        ModeGuard guard{sink};
        guard.alt_screen(true);
        guard.restore();
        guard.restore();
    }

    REQUIRE(sink.buf == "\x1b[?1049h\x1b[?1049l");
}

#include <catch2/catch_test_macros.hpp>

#include <utility>

#include "ansi/kitty_keyboard.hpp"
#include "ansi/sink.hpp"

using namespace ansi;

TEST_CASE("Kitty keyboard flags serialize", "[kitty_keyboard]") {
    StringSink sink;

    set_keyboard_flags(sink, KeyboardFlags::Disambiguate);
    REQUIRE(sink.buf == "\x1b[=1u");

    sink.buf.clear();
    set_keyboard_flags(sink, KeyboardFlags::Disambiguate |
                                 KeyboardFlags::AlternateKeys);
    REQUIRE(sink.buf == "\x1b[=5u");

    sink.buf.clear();
    set_keyboard_flags(sink, KeyboardFlags::EventTypes, KeyboardSetMode::Or);
    REQUIRE(sink.buf == "\x1b[=2;2u");

    sink.buf.clear();
    set_keyboard_flags(sink, KeyboardFlags::EventTypes, KeyboardSetMode::AndNot);
    REQUIRE(sink.buf == "\x1b[=2;3u");
}

TEST_CASE("Kitty keyboard push and pop serialize", "[kitty_keyboard]") {
    StringSink sink;

    push_keyboard_flags(sink);
    REQUIRE(sink.buf == "\x1b[>u");

    sink.buf.clear();
    push_keyboard_flags(sink, KeyboardFlags::EventTypes);
    REQUIRE(sink.buf == "\x1b[>2u");

    sink.buf.clear();
    pop_keyboard_flags(sink);
    REQUIRE(sink.buf == "\x1b[<u");

    sink.buf.clear();
    pop_keyboard_flags(sink, 3);
    REQUIRE(sink.buf == "\x1b[<3u");
}

TEST_CASE("Kitty keyboard query and enable helpers", "[kitty_keyboard]") {
    StringSink sink;

    query_keyboard_flags(sink);
    REQUIRE(sink.buf == "\x1b[?u");

    sink.buf.clear();
    enable_keyboard(sink);
    REQUIRE(sink.buf == "\x1b[=31u");

    sink.buf.clear();
    disable_keyboard(sink);
    REQUIRE(sink.buf == "\x1b[=0u");
}

TEST_CASE("KeyboardGuard pushes and pops", "[kitty_keyboard]") {
    StringSink sink;

    {
        KeyboardGuard guard{sink};
        guard.enable(KeyboardFlags::Disambiguate | KeyboardFlags::EventTypes);
    }

    REQUIRE(sink.buf == "\x1b[>u\x1b[=3u\x1b[<u");
}

TEST_CASE("KeyboardGuard supports move", "[kitty_keyboard]") {
    StringSink sink;

    {
        KeyboardGuard first{sink};
        KeyboardGuard second{std::move(first)};
        second.disable();
    }

    REQUIRE(sink.buf == "\x1b[>u\x1b[=0u\x1b[<u");
}

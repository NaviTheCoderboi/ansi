#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/strip.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("strip removes SGR and keeps text", "[strip]") {
    REQUIRE(strip("\x1b[31mhello\x1b[0m world") == "hello world");
    REQUIRE(strip("\x1b[1;4:3;38;2;1;2;3mstyled\x1b[0m") == "styled");
}

TEST_CASE("strip removes OSC payloads", "[strip]") {
    REQUIRE(strip("\x1b]8;;https://example.test\x1b\\link\x1b]8;;\x1b\\") ==
            "link");
    REQUIRE(strip("\x1b]0;window title\x07text") == "text");
}

TEST_CASE("strip keeps newline and tab", "[strip]") {
    REQUIRE(strip("a\nb\tc") == "a\nb\tc");
    REQUIRE(strip("\x1b[31ma\n\tb\x1b[0m") == "a\n\tb");
}

TEST_CASE("strip drops other C0 controls", "[strip]") {
    const std::string with_nul{
        "a\x07"
        "b\x00"
        "c",
        5};
    REQUIRE(strip(with_nul) == "abc");
    REQUIRE(strip("a\rb") == "ab");
}

TEST_CASE("strip sink overload writes directly", "[strip]") {
    StringSink sink;
    strip(sink, "\x1b[32mok\x1b[0m");

    REQUIRE(sink.buf == "ok");
}

TEST_CASE("strip handles sequences at chunk boundaries", "[strip]") {
    REQUIRE(strip("\x1b[31mab\x1b[0m\x1b[32mcd\x1b[0m") == "abcd");
}

TEST_CASE("strip does not leak style", "[strip]") {
    const std::string plain = strip("\x1b[31mred\x1b[0m");
    REQUIRE(text_test::clean(plain));
}

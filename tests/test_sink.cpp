#include <catch2/catch_test_macros.hpp>

#include "ansi/sink.hpp"

using namespace ansi;

TEST_CASE("StringSink", "[sink]") {
    StringSink s;

    SECTION("Initially empty") { REQUIRE(s.buf.empty()); }

    SECTION("Appends strings") {
        s.write("Hello");
        s.write(" ");
        s.write("World");

        REQUIRE(s.buf == "Hello World");
    }

    SECTION("Accepts string_view") {
        std::string_view sv = "Glossy";

        s.write(sv);

        REQUIRE(s.buf == "Glossy");
    }

    SECTION("Accepts empty strings") {
        s.write("");

        REQUIRE(s.buf.empty());
    }
}
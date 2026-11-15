#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <limits>

#include "ansi/csi.hpp"

using namespace ansi;

TEST_CASE("CSI writes unsigned integers", "[csi]") {
    StringSink sink;

    fmt::write_uint(sink, 0);
    REQUIRE(sink.buf == "0");

    sink.buf.clear();
    fmt::write_uint(sink, 42);
    REQUIRE(sink.buf == "42");

    sink.buf.clear();
    fmt::write_uint(sink, std::numeric_limits<std::uint64_t>::max());
    REQUIRE(sink.buf == "18446744073709551615");
}

TEST_CASE("CSI writes control sequences", "[csi]") {
    StringSink sink;

    SECTION("Without parameters") {
        fmt::csi(sink, 'm');
        REQUIRE(sink.buf == "\x1b[m");
    }

    SECTION("With one parameter") {
        fmt::csi(sink, std::uint64_t{25}, 'm');
        REQUIRE(sink.buf == "\x1b[25m");
    }

    SECTION("With two parameters") {
        fmt::csi(sink, std::uint64_t{12}, std::uint64_t{34}, 'H');
        REQUIRE(sink.buf == "\x1b[12;34H");
    }
}

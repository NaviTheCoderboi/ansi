#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/describe.hpp"

using namespace ansi;

TEST_CASE("describe formats printable text and controls", "[describe]") {
    REQUIRE(describe(Print{"hello"}) == "TEXT \"hello\"");
    REQUIRE(describe(Print{"a\"b\\c\x01"}) == "TEXT \"a\\\"b\\\\c\\x01\"");
    REQUIRE(describe(Execute{0x1B}) == "C0 0x1B");
    REQUIRE(describe(Execute{0x00}) == "C0 0x00");
}

TEST_CASE("describe formats CSI sequences", "[describe]") {
    Csi csi;
    csi.params.count = 1;
    csi.params.values[0] = 25;
    csi.private_marker = '?';
    csi.final = 'm';

    REQUIRE(describe(csi) == "CSI ?25m");

    csi = {};
    csi.params.count = 2;
    csi.params.values[0] = 1;
    csi.params.values[1] = 2;
    csi.final = 'm';

    REQUIRE(describe(csi) == "CSI 1;2m");

    csi.params.colon_mask = 1u << 1;
    REQUIRE(describe(csi) == "CSI 1:2m");
}

TEST_CASE("describe formats ESC and SS3 sequences", "[describe]") {
    REQUIRE(describe(Esc{.intermediates = {}, .final = 'A'}) == "ESC A");
    REQUIRE(
        describe(Esc{.intermediates = Intermediates{.bytes = {'$'}, .count = 1},
                     .final = 'p'}) == "ESC $p");
    REQUIRE(describe(Ss3{'P'}) == "SS3 P");
}

TEST_CASE("describe formats OSC payloads", "[describe]") {
    REQUIRE(describe(Osc{"8;;https://example.test"}) ==
            "OSC \"8;;https://example.test\"");
    REQUIRE(describe(Osc{"0;title\x07"}) == "OSC \"0;title\\x07\"");
}

TEST_CASE("describe formats DCS payloads", "[describe]") {
    REQUIRE(describe(Dcs{.params = {},
                         .intermediates = {},
                         .private_marker = '>',
                         .final = '|',
                         .payload = "XTerm(370)"}) == "DCS >| \"XTerm(370)\"");

    REQUIRE(
        describe(Dcs{.params = CsiParams{.values = {1, 2}, .count = 2},
                     .intermediates = Intermediates{.bytes = {'$'}, .count = 1},
                     .private_marker = 0,
                     .final = 'q',
                     .payload = "data"}) == "DCS 1;2$q \"data\"");
}

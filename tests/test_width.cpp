#include <catch2/catch_test_macros.hpp>
#include <clocale>
#include <initializer_list>
#include <string>
#include <string_view>

#include "ansi/sink.hpp"
#include "ansi/utf8.hpp"
#include "ansi/width.hpp"

using namespace ansi;

namespace {

std::string utf8(std::initializer_list<char32_t> code_points) {
    StringSink sink;
    for (const char32_t cp : code_points) REQUIRE(encode(cp, sink));
    return sink.buf;
}

}  // namespace

TEST_CASE("code point widths", "[width]") {
    REQUIRE(cp_width(0x41) == 1);
    REQUIRE(cp_width(0x7F) == 0);
    REQUIRE(cp_width(0x0A) == 0);
    REQUIRE(cp_width(0x0301) == 0);
    REQUIRE(cp_width(0x200D) == 0);
    REQUIRE(cp_width(0x4E2D) == 2);
    REQUIRE(cp_width(0xFF21) == 2);
    REQUIRE(cp_width(0x1F600) == 2);
    REQUIRE(cp_width(0x2764) == 1);
    REQUIRE(cp_width(0x1F1E6) == 2);
    REQUIRE(cp_width(0x00A1) == 1);
    REQUIRE(cp_width(0x00A1, WidthOptions{.ambiguous_wide = true}) == 2);
}

TEST_CASE("grapheme widths", "[width]") {
    SECTION("ASCII and combining marks") {
        REQUIRE(grapheme_width("A") == 1);
        REQUIRE(grapheme_width(utf8({0x65, 0x0301})) == 1);
        REQUIRE(grapheme_width(utf8({0x0301})) == 0);
    }

    SECTION("leading zero-width characters do not hide the base") {
        REQUIRE(grapheme_width(utf8({0x0600, 0x31})) == 1);
        REQUIRE(grapheme_width(utf8({0x0600, 0x4E2D})) == 2);
        REQUIRE(grapheme_width(utf8({0x0600, 0x1F600})) == 2);
        REQUIRE(grapheme_width(utf8({0x094D, 0x0915})) == 1);
    }

    SECTION("wide and fullwidth characters") {
        REQUIRE(grapheme_width(utf8({0x4E2D})) == 2);
        REQUIRE(grapheme_width(utf8({0xFF21})) == 2);
    }

    SECTION("emoji") {
        REQUIRE(grapheme_width(utf8({0x1F600})) == 2);
        REQUIRE(grapheme_width(utf8({0x2764})) == 1);
        REQUIRE(grapheme_width(utf8({0x2764, 0xFE0F})) == 2);
        REQUIRE(grapheme_width(utf8({0x2764, 0xFE0E})) == 1);
        REQUIRE(grapheme_width(utf8({0x2764, 0xFE0F, 0xFE0E})) == 1);
        REQUIRE(grapheme_width(utf8({0x2764, 0xFE0E, 0xFE0F})) == 2);
        REQUIRE(grapheme_width(utf8({0x31, 0xFE0F, 0x20E3})) == 2);
    }

    SECTION("flags and ZWJ sequences") {
        REQUIRE(grapheme_width(utf8({0x1F1E6, 0x1F1E7})) == 2);
        REQUIRE(grapheme_width(utf8({0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467,
                                     0x200D, 0x1F466})) == 2);
    }
}

TEST_CASE("string widths", "[width]") {
    REQUIRE(string_width("") == 0);
    REQUIRE(string_width("hello") == 5);
    REQUIRE(string_width("a\nb") == 2);
    REQUIRE(string_width(utf8({0x61, 0x0301, 0x4E2D, 0xFF21, 0x1F600, 0x20,
                               0x1F1E6, 0x1F1E7})) == 10);

    const auto ambiguous = utf8({0x00A1});
    REQUIRE(string_width(ambiguous) == 1);
    REQUIRE(string_width(ambiguous, WidthOptions{.ambiguous_wide = true}) == 2);
}

TEST_CASE("wcwidth sanity check", "[width]") {
    std::setlocale(LC_CTYPE, "C.UTF-8");

    const char32_t code_points[] = {0x41,   0x0301,  0x4E2D,
                                    0xFF21, 0x1F600, 0x2764};

    for (const char32_t cp : code_points) {
        const int native = ::wcwidth(static_cast<wchar_t>(cp));
        if (native < 0) continue;

        INFO("U+" << std::hex << static_cast<unsigned>(cp));
        CHECK(cp_width(cp) == native);
    }
}
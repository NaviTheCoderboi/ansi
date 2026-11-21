#include <catch2/catch_test_macros.hpp>

#include "ansi/unicode_tables.hpp"

using namespace ansi;

TEST_CASE("Unicode tables expose their version", "[unicode]") {
    REQUIRE(k_unicode_version == "18.0.0");
}

TEST_CASE("Grapheme break properties are looked up correctly", "[unicode]") {
    REQUIRE(grapheme_break(U'A') == GraphemeBreak::Other);
    REQUIRE(grapheme_break(U'\r') == GraphemeBreak::CR);
    REQUIRE(grapheme_break(U'\n') == GraphemeBreak::LF);
    REQUIRE(grapheme_break(U'\t') == GraphemeBreak::Control);
    REQUIRE(grapheme_break(0x0301) == GraphemeBreak::Extend);
    REQUIRE(grapheme_break(0x200D) == GraphemeBreak::ZWJ);
    REQUIRE(grapheme_break(0x1F1E6) == GraphemeBreak::RegionalIndicator);
    REQUIRE(grapheme_break(0x0600) == GraphemeBreak::Prepend);
    REQUIRE(grapheme_break(0x0903) == GraphemeBreak::SpacingMark);
    REQUIRE(grapheme_break(0x1100) == GraphemeBreak::L);
    REQUIRE(grapheme_break(0x1160) == GraphemeBreak::V);
    REQUIRE(grapheme_break(0x11A8) == GraphemeBreak::T);
    REQUIRE(grapheme_break(0xAC00) == GraphemeBreak::LV);
    REQUIRE(grapheme_break(0xAC01) == GraphemeBreak::LVT);
    REQUIRE(grapheme_break(0x0378) == GraphemeBreak::Other);
}

TEST_CASE("East Asian width properties are looked up correctly", "[unicode]") {
    REQUIRE(east_asian_width(0x0041) == EastAsianWidth::Narrow);
    REQUIRE(east_asian_width(0x00A1) == EastAsianWidth::Ambiguous);
    REQUIRE(east_asian_width(0x20A9) == EastAsianWidth::Halfwidth);
    REQUIRE(east_asian_width(0x4E2D) == EastAsianWidth::Wide);
    REQUIRE(east_asian_width(0xFF21) == EastAsianWidth::Fullwidth);
    REQUIRE(east_asian_width(0x0378) == EastAsianWidth::Neutral);
}

TEST_CASE("Indic conjunct properties are looked up correctly", "[unicode]") {
    REQUIRE(indic_conjunct_break(U'A') == IndicConjunctBreak::None);
    REQUIRE(indic_conjunct_break(0x0301) == IndicConjunctBreak::Extend);
    REQUIRE(indic_conjunct_break(0x0915) == IndicConjunctBreak::Consonant);
    REQUIRE(indic_conjunct_break(0x094D) == IndicConjunctBreak::Linker);
}

TEST_CASE("Emoji properties are looked up correctly", "[unicode]") {
    REQUIRE_FALSE(is_extended_pictographic(U'A'));
    REQUIRE(is_extended_pictographic(0x2764));
    REQUIRE(is_extended_pictographic(0x1F600));

    REQUIRE_FALSE(is_emoji_presentation(0x2764));
    REQUIRE(is_emoji_presentation(0x23F3));
    REQUIRE(is_emoji_presentation(0x1F600));
}

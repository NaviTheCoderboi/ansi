#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/measure.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("width ignores escape sequences", "[measure]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(width("", model) == 0);
        REQUIRE(width("hello", model) == 5);
        REQUIRE(width("\x1b[31mhello\x1b[0m", model) == 5);
        REQUIRE(width("ab\x1b[1;4:3mcd\x1b[0mef", model) == 6);
        REQUIRE(width("\x1b]8;;https://example.test\x1b\\link\x1b]8;;\x1b\\",
                      model) == 4);
    }
}

TEST_CASE("width counts graphemes, not code points", "[measure]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(width(text_test::utf8({0x65, 0x0301}), model) == 1);
        REQUIRE(width(text_test::utf8({0x4E2D, 0x4E2D}), model) == 4);
        REQUIRE(width(text_test::utf8({0x1F1E6, 0x1F1E7}), model) == 2);
    }
}

TEST_CASE("width of multi-code-point clusters depends on the text model",
          "[measure][text_model]") {
    const std::string family = text_test::utf8(
        {0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 0x200D, 0x1F466});
    const std::string flag = text_test::utf8({0x1F1E6, 0x1F1E7});
    const std::string vs16 = text_test::utf8({0x2764, 0xFE0F});

    REQUIRE(width(family, TextModel::Grapheme) == 2);
    REQUIRE(width(family, TextModel::Codepoint) == 8);

    REQUIRE(width(flag, TextModel::Grapheme) == 2);
    REQUIRE(width(flag, TextModel::Codepoint) == 2);

    REQUIRE(width(vs16, TextModel::Grapheme) == 2);
    REQUIRE(width(vs16, TextModel::Codepoint) == 1);
}

TEST_CASE("width policy for layout controls", "[measure]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(width("a\nb", model) == 2);
        REQUIRE(width("a\tb", model) == 2);
        REQUIRE(width("a\n\tb", model) == 2);

        REQUIRE(width("a\rb", model) == 2);
    }
}

TEST_CASE("width concatenates printable runs before segmenting", "[measure]") {
    for (const TextModel model : text_test::models) {
        const auto text = std::string{"e\x1b[31m"} + "\xCC\x81" + "\x1b[0m";
        REQUIRE(width(text, model) == 1);
    }
}

#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/wrap.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("wrap breaks at the column limit", "[wrap]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "abcdef", 3, model);
                }) == "abc\ndef");

        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "abcdefghij", 3, model);
                }) == "abc\ndef\nghi\nj");

        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "abc", 3, model);
                }) == "abc");

        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "ab", 0, model);
                }) == "a\nb");
    }
}

TEST_CASE("wrap carries style across inserted newlines", "[wrap]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "\x1b[31mabcdef\x1b[0m", 3, model);
                }) == "\x1b[31mabc\x1b[0m\n\x1b[0;31mdef\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "\x1b[31mabcdef", 3, model);
                }) == "\x1b[31mabc\x1b[0m\n\x1b[0;31mdef\x1b[0m");
    }
}

TEST_CASE("wrap treats existing newlines as line breaks", "[wrap]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "ab\ncd", 10, model);
                }) == "ab\ncd");

        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "\x1b[31mab\ncd\x1b[0m", 10, model);
                }) == "\x1b[31mab\x1b[0m\n\x1b[0;31mcd\x1b[0m");
    }
}

TEST_CASE("wrap never splits wide graphemes", "[wrap]") {
    const std::string cjk = "\xE4\xB8\xAD";

    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "a" + cjk + "b", 2, model);
                }) == "a\n" + cjk + "\nb");

        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, cjk + "b", 1, model);
                }) == cjk + "\nb");
    }
}

TEST_CASE("wrap handles multi-code-point clusters per text model",
          "[wrap][text_model]") {
    const std::string family = text_test::utf8(
        {0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 0x200D, 0x1F466});
    const std::string flag = text_test::utf8({0x1F1E6, 0x1F1E7});
    const std::string vs16 = text_test::utf8({0x2764, 0xFE0F});

    const std::string man_zwj = text_test::utf8({0x1F468, 0x200D});
    const std::string woman_zwj = text_test::utf8({0x1F469, 0x200D});
    const std::string girl_zwj = text_test::utf8({0x1F467, 0x200D});
    const std::string boy = text_test::utf8({0x1F466});
    const std::string ri_a = text_test::utf8({0x1F1E6});
    const std::string ri_b = text_test::utf8({0x1F1E7});

    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, family + "x", 2, TextModel::Grapheme);
            }) == family + "\nx");
    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, family + "x", 2, TextModel::Codepoint);
            }) == man_zwj + "\n" + woman_zwj + "\n" + girl_zwj + "\n" + boy +
                    "\nx");

    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, "a" + family + "b", 2, TextModel::Grapheme);
            }) == "a\n" + family + "\nb");
    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, "a" + family + "b", 2, TextModel::Codepoint);
            }) == "a\n" + man_zwj + "\n" + woman_zwj + "\n" + girl_zwj + "\n" +
                    boy + "\nb");

    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, flag + "x", 1, TextModel::Grapheme);
            }) == flag + "\nx");
    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, flag + "x", 1, TextModel::Codepoint);
            }) == ri_a + "\n" + ri_b + "\nx");

    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, vs16 + "x", 2, TextModel::Grapheme);
            }) == vs16 + "\nx");
    REQUIRE(text_test::render([&](auto& out) {
                wrap(out, vs16 + "x", 2, TextModel::Codepoint);
            }) == vs16 + "x");
}

TEST_CASE("wrap preserves spaces and tabs", "[wrap]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "abc def", 4, model);
                }) == "abc \ndef");

        REQUIRE(text_test::render([&](auto& out) {
                    wrap(out, "a\tb", 2, model);
                }) == "a\tb");
    }
}

TEST_CASE("wrap does not leak style or links", "[wrap]") {
    const std::string input =
        "\x1b[41m\x1b]8;;https://example.test\x1b\\hello world"
        "\x1b]8;;\x1b\\\x1b[0m";

    for (const TextModel model : text_test::models) {
        for (int width = 1; width <= 12; ++width) {
            const std::string output = text_test::render(
                [&](auto& out) { wrap(out, input, width, model); });

            REQUIRE(text_test::clean(output));
        }
    }
}

TEST_CASE("wrap is clean for random styled input", "[wrap]") {
    text_test::Rng rng{0xABCDEF01};

    for (int iteration = 0; iteration < 200; ++iteration) {
        const std::string input = text_test::random_styled(rng, 30);
        const int width = rng.range(1, 12);

        for (const TextModel model : text_test::models) {
            const std::string output = text_test::render(
                [&](auto& out) { wrap(out, input, width, model); });

            REQUIRE(text_test::clean(output));
        }
    }
}

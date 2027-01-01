#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/cut.hpp"
#include "ansi/strip.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("cut extracts a column range", "[cut]") {
    const std::string input = "\x1b[31mhello\x1b[0m world";

    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 0, 5, model);
                }) == "\x1b[0;31mhello\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 1, 4, model);
                }) == "\x1b[0;31mell\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 6, 11, model);
                }) == "world");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 0, 11, model);
                }) == "\x1b[0;31mhello\x1b[0m world");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 5, 6, model);
                }) == " ");
    }
}

TEST_CASE("cut preserves style changes inside the range", "[cut]") {
    const std::string input = "\x1b[31mab\x1b[32mcd\x1b[0m";

    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 0, 4, model);
                }) == "\x1b[0;31mab\x1b[0;32mcd\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "a\x1b[31mbc", 1, 3, model);
                }) == "\x1b[0;31mbc\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[31mab\x1b[0mcd", 1, 3, model);
                }) == "\x1b[0;31mb\x1b[0mc");
    }
}

TEST_CASE("cut interprets SGR subparameters", "[cut][tracker]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[4:3mhello", 0, 1, model);
                }) == "\x1b[0;4:3mh\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[38:2::1:2:3mhello", 0, 1, model);
                }) == "\x1b[0;38;2;1;2;3mh\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[38;2;1;2;3mhello", 0, 1, model);
                }) == "\x1b[0;38;2;1;2;3mh\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[38;5;200mhello", 0, 1, model);
                }) == "\x1b[0;38;5;200mh\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[48:2::4:5:6mhello", 0, 1, model);
                }) == "\x1b[0;48;2;4;5;6mh\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[58:5:100mhello", 0, 1, model);
                }) == "\x1b[0;58;5;100mh\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[31m\x1b[mhello", 0, 1, model);
                }) == "h");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b[31m\x1b[0mhello", 0, 1, model);
                }) == "h");
    }
}

TEST_CASE("cut handles wide graphemes at the boundaries", "[cut]") {
    const std::string cjk = "\xE4\xB8\xAD";
    const std::string text = "a" + cjk + "b";

    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, text, 1, 3, model);
                }) == cjk);

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, text, 2, 4, model);
                }) == " b");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, text, 1, 2, model);
                }) == " ");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, text, 0, 2, model);
                }) == "a ");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, text, 2, 3, model);
                }) == " ");
    }
}

TEST_CASE("cut handles multi-code-point clusters per text model",
          "[cut][text_model]") {
    const std::string family = text_test::utf8(
        {0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 0x200D, 0x1F466});
    const std::string flag = text_test::utf8({0x1F1E6, 0x1F1E7});
    const std::string vs16 = text_test::utf8({0x2764, 0xFE0F});

    const std::string emoji_text = family + "x";
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 0, 2, TextModel::Grapheme);
            }) == family);
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 0, 2, TextModel::Codepoint);
            }) == text_test::utf8({0x1F468, 0x200D}));
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 1, 2, TextModel::Grapheme);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 1, 2, TextModel::Codepoint);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 0, 1, TextModel::Grapheme);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 0, 1, TextModel::Codepoint);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 2, 4, TextModel::Grapheme);
            }) == "x");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 2, 4, TextModel::Codepoint);
            }) == text_test::utf8({0x1F469, 0x200D}));
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 0, 4, TextModel::Grapheme);
            }) == family + "x");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, emoji_text, 0, 4, TextModel::Codepoint);
            }) == text_test::utf8({0x1F468, 0x200D, 0x1F469, 0x200D}));

    const std::string flag_text = flag + "x";
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 0, 1, TextModel::Grapheme);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 0, 1, TextModel::Codepoint);
            }) == text_test::utf8({0x1F1E6}));
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 1, 2, TextModel::Grapheme);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 1, 2, TextModel::Codepoint);
            }) == text_test::utf8({0x1F1E7}));
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 0, 2, TextModel::Grapheme);
            }) == flag);
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 0, 2, TextModel::Codepoint);
            }) == flag);
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 2, 3, TextModel::Grapheme);
            }) == "x");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, flag_text, 2, 3, TextModel::Codepoint);
            }) == "x");

    const std::string vs16_text = vs16 + "x";
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, vs16_text, 0, 1, TextModel::Grapheme);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, vs16_text, 0, 1, TextModel::Codepoint);
            }) == vs16);
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, vs16_text, 1, 2, TextModel::Grapheme);
            }) == " ");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, vs16_text, 1, 2, TextModel::Codepoint);
            }) == "x");
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, vs16_text, 0, 2, TextModel::Grapheme);
            }) == vs16);
    REQUIRE(text_test::render([&](auto& out) {
                cut(out, vs16_text, 0, 2, TextModel::Codepoint);
            }) == vs16 + "x");
}

TEST_CASE("cut reopens and closes hyperlinks", "[cut]") {
    const std::string input =
        "\x1b]8;;https://example.test\x1b\\hello\x1b]8;;\x1b\\ world";

    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 1, 3, model);
                }) == "\x1b]8;;https://example.test\x1b\\el\x1b]8;;\x1b\\");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, input, 6, 11, model);
                }) == "world");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "\x1b]8;id=1;https://example.test\x1b\\hi", 0, 1,
                        model);
                }) == "\x1b]8;id=1;https://example.test\x1b\\h\x1b]8;;\x1b\\");
    }
}

TEST_CASE("cut returns nothing for an empty range", "[cut]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "hello", 3, 3, model);
                }) == "");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "hello", 4, 2, model);
                }) == "");

        REQUIRE(text_test::render([&](auto& out) {
                    cut(out, "hello", 10, 12, model);
                }) == "");
    }
}

TEST_CASE("cut does not leak style or links", "[cut]") {
    const std::string input =
        "\x1b[41m\x1b]8;;https://example.test\x1b\\hello world"
        "\x1b]8;;\x1b\\\x1b[0m";

    for (const TextModel model : text_test::models) {
        for (int start = 0; start < 12; ++start) {
            for (int end = start; end <= 12; ++end) {
                const std::string output = text_test::render(
                    [&](auto& out) { cut(out, input, start, end, model); });

                REQUIRE(text_test::clean(output));
            }
        }
    }
}

TEST_CASE("cut is clean for random styled input", "[cut]") {
    text_test::Rng rng{0xDEADBEEF};

    for (int iteration = 0; iteration < 200; ++iteration) {
        const std::string input = text_test::random_styled(rng, 30);
        const int start = rng.range(0, 20);
        const int end = rng.range(start, 30);

        for (const TextModel model : text_test::models) {
            const std::string output = text_test::render(
                [&](auto& out) { cut(out, input, start, end, model); });

            REQUIRE(text_test::clean(output));
        }
    }
}

TEST_CASE("strip(cut(s, a, b)) matches the plain substring", "[cut]") {
    text_test::Rng rng{0x12345678};

    for (int iteration = 0; iteration < 200; ++iteration) {
        const std::string input = text_test::random_styled(rng, 24);
        const std::string plain = strip(input);

        const int start = rng.range(0, static_cast<int>(plain.size()));
        const int end = rng.range(start, static_cast<int>(plain.size()));

        for (const TextModel model : text_test::models) {
            const std::string output = text_test::render(
                [&](auto& out) { cut(out, input, start, end, model); });

            REQUIRE(strip(output) == plain.substr(start, end - start));
        }
    }
}

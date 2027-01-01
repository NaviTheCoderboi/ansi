#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/truncate.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("truncate cuts at the column limit", "[truncate]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "hello world", 5, model);
                }) == "hello");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "hello", 5, model);
                }) == "hello");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "hello", 10, model);
                }) == "hello");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "hello", 0, model);
                }) == "");
    }
}

TEST_CASE("truncate reserves room for the tail", "[truncate]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "hello world", 6, "\xE2\x80\xA6", model);
                }) == "hello\xE2\x80\xA6");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "hello", 5, "\xE2\x80\xA6", model);
                }) == "hello");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "abcd", 1, "\xE2\x80\xA6", model);
                }) == "\xE2\x80\xA6");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "abcd", 1, "...", model);
                }) == "");
    }
}

TEST_CASE("truncate preserves escapes until the cut", "[truncate]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "\x1b[31mhello\x1b[0m world", 8,
                             "\xE2\x80\xA6", model);
                }) == "\x1b[31mhello\x1b[0m w\xE2\x80\xA6");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "\x1b[31mhello\x1b[0m world", 9,
                             "\xE2\x80\xA6", model);
                }) == "\x1b[31mhello\x1b[0m wo\xE2\x80\xA6");
    }
}

TEST_CASE("truncate resets an open style", "[truncate]") {
    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "\x1b[31mhello", 5, model);
                }) == "\x1b[31mhello\x1b[0m");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "\x1b[4:3mhello", 2, model);
                }) == "\x1b[4:3mhe\x1b[0m");
    }
}

TEST_CASE("truncate never splits a wide grapheme", "[truncate]") {
    const std::string cjk = "\xE4\xB8\xAD";

    for (const TextModel model : text_test::models) {
        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "ab" + cjk, 3, model);
                }) == "ab");

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "ab" + cjk, 4, model);
                }) == "ab" + cjk);

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "a" + cjk + "b", 3, model);
                }) == "a" + cjk);

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "ab" + cjk + "c", 4, model);
                }) == "ab" + cjk);

        REQUIRE(text_test::render([&](auto& out) {
                    truncate(out, "abcd", 3, "\xE2\x80\xA6", model);
                }) == "ab\xE2\x80\xA6");
    }
}

TEST_CASE("truncate handles multi-code-point clusters per text model",
          "[truncate][text_model]") {
    const std::string family = text_test::utf8(
        {0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 0x200D, 0x1F466});
    const std::string flag = text_test::utf8({0x1F1E6, 0x1F1E7});
    const std::string vs16 = text_test::utf8({0x2764, 0xFE0F});

    const std::string man_zwj = text_test::utf8({0x1F468, 0x200D});
    const std::string woman_zwj = text_test::utf8({0x1F469, 0x200D});
    const std::string ri_a = text_test::utf8({0x1F1E6});

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, family + "x", 2, TextModel::Grapheme);
            }) == family);
    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, family + "x", 2, TextModel::Codepoint);
            }) == man_zwj);

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, family + "x", 4, TextModel::Grapheme);
            }) == family + "x");
    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, family + "x", 4, TextModel::Codepoint);
            }) == man_zwj + woman_zwj);

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, family, 1, TextModel::Grapheme);
            }) == "");
    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, family, 1, TextModel::Codepoint);
            }) == "");

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, flag + "x", 1, TextModel::Grapheme);
            }) == "");
    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, flag + "x", 1, TextModel::Codepoint);
            }) == ri_a);

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, vs16 + "x", 1, TextModel::Grapheme);
            }) == "");
    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, vs16 + "x", 1, TextModel::Codepoint);
            }) == vs16);

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, vs16 + "x", 2, TextModel::Grapheme);
            }) == vs16);
    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, vs16 + "x", 2, TextModel::Codepoint);
            }) == vs16 + "x");
}

TEST_CASE("truncate does not leak style or links", "[truncate]") {
    const std::string input =
        "\x1b[41m\x1b]8;;https://example.test\x1b\\hello world"
        "\x1b]8;;\x1b\\\x1b[0m";

    for (const TextModel model : text_test::models) {
        const std::string output = text_test::render([&](auto& out) {
            truncate(out, input, 5, "\xE2\x80\xA6", model);
        });

        REQUIRE(text_test::clean(output));
    }
}

TEST_CASE("truncate is clean for random styled input", "[truncate]") {
    text_test::Rng rng{0x0BADF00D};

    for (int iteration = 0; iteration < 200; ++iteration) {
        const std::string input = text_test::random_styled(rng, 30);
        const int max_width = rng.range(0, 20);

        for (const TextModel model : text_test::models) {
            const std::string output = text_test::render([&](auto& out) {
                truncate(out, input, max_width, "\xE2\x80\xA6", model);
            });

            REQUIRE(text_test::clean(output));
        }
    }
}

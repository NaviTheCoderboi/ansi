#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/truncate.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("truncate cuts at the column limit", "[truncate]") {
    REQUIRE(text_test::render(
                [](auto& out) { truncate(out, "hello world", 5); }) == "hello");

    REQUIRE(text_test::render([](auto& out) { truncate(out, "hello", 5); }) ==
            "hello");

    REQUIRE(text_test::render([](auto& out) { truncate(out, "hello", 10); }) ==
            "hello");

    REQUIRE(text_test::render([](auto& out) { truncate(out, "hello", 0); }) ==
            "");
}

TEST_CASE("truncate reserves room for the tail", "[truncate]") {
    REQUIRE(text_test::render([](auto& out) {
                truncate(out, "hello world", 6, "\xE2\x80\xA6");
            }) == "hello\xE2\x80\xA6");

    REQUIRE(text_test::render([](auto& out) {
                truncate(out, "hello", 5, "\xE2\x80\xA6");
            }) == "hello");

    REQUIRE(text_test::render([](auto& out) {
                truncate(out, "abcd", 1, "\xE2\x80\xA6");
            }) == "\xE2\x80\xA6");

    REQUIRE(text_test::render(
                [](auto& out) { truncate(out, "abcd", 1, "..."); }) == "");
}

TEST_CASE("truncate preserves escapes until the cut", "[truncate]") {
    REQUIRE(text_test::render([](auto& out) {
                truncate(out, "\x1b[31mhello\x1b[0m world", 8, "\xE2\x80\xA6");
            }) == "\x1b[31mhello\x1b[0m w\xE2\x80\xA6");

    REQUIRE(text_test::render([](auto& out) {
                truncate(out, "\x1b[31mhello\x1b[0m world", 9, "\xE2\x80\xA6");
            }) == "\x1b[31mhello\x1b[0m wo\xE2\x80\xA6");
}

TEST_CASE("truncate resets an open style", "[truncate]") {
    REQUIRE(text_test::render([](auto& out) {
                truncate(out, "\x1b[31mhello", 5);
            }) == "\x1b[31mhello\x1b[0m");

    REQUIRE(text_test::render([](auto& out) {
                truncate(out, "\x1b[4:3mhello", 2);
            }) == "\x1b[4:3mhe\x1b[0m");
}

TEST_CASE("truncate never splits a wide grapheme", "[truncate]") {
    const std::string cjk = "\xE4\xB8\xAD";

    REQUIRE(text_test::render(
                [&](auto& out) { truncate(out, "ab" + cjk, 3); }) == "ab");

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, "ab" + cjk, 4);
            }) == "ab" + cjk);

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, "a" + cjk + "b", 3);
            }) == "a" + cjk);

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, "ab" + cjk + "c", 4);
            }) == "ab" + cjk);

    REQUIRE(text_test::render([&](auto& out) {
                truncate(out, "abcd", 3, "\xE2\x80\xA6");
            }) == "ab\xE2\x80\xA6");

    const std::string family = text_test::utf8(
        {0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 0x200D, 0x1F466});

    REQUIRE(text_test::render(
                [&](auto& out) { truncate(out, family + "x", 2); }) == family);

    REQUIRE(text_test::render([&](auto& out) { truncate(out, family, 1); }) ==
            "");
}

TEST_CASE("truncate does not leak style or links", "[truncate]") {
    const std::string input =
        "\x1b[41m\x1b]8;;https://example.test\x1b\\hello world"
        "\x1b]8;;\x1b\\\x1b[0m";

    const std::string output = text_test::render(
        [&](auto& out) { truncate(out, input, 5, "\xE2\x80\xA6"); });

    REQUIRE(text_test::clean(output));
}

TEST_CASE("truncate is clean for random styled input", "[truncate]") {
    text_test::Rng rng{0x0BADF00D};

    for (int iteration = 0; iteration < 200; ++iteration) {
        const std::string input = text_test::random_styled(rng, 30);
        const int max_width = rng.range(0, 20);

        const std::string output = text_test::render([&](auto& out) {
            truncate(out, input, max_width, "\xE2\x80\xA6");
        });

        REQUIRE(text_test::clean(output));
    }
}

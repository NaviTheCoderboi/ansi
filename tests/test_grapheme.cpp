#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "ansi/grapheme.hpp"
#include "ansi/sink.hpp"
#include "ansi/utf8.hpp"

using namespace ansi;

#ifndef ANSI_DATA_DIR
#define ANSI_DATA_DIR "data"
#endif

namespace {

std::string bytes(std::initializer_list<unsigned> values) {
    std::string out;
    for (const unsigned value : values) out.push_back(static_cast<char>(value));
    return out;
}

std::string utf8(std::initializer_list<char32_t> code_points) {
    StringSink sink;
    for (const char32_t cp : code_points) REQUIRE(encode(cp, sink));
    return sink.buf;
}

std::vector<std::size_t> cluster_lengths(std::string_view text) {
    std::vector<std::size_t> lengths;
    std::size_t offset = 0;
    while (offset < text.size()) {
        const auto len = next_grapheme(text.substr(offset));
        REQUIRE(len > 0);
        lengths.push_back(len);
        offset += len;
    }
    return lengths;
}

}  // namespace

TEST_CASE("hand-written grapheme clusters", "[grapheme]") {
    SECTION("CRLF is one cluster") {
        const auto text = utf8({0x0D, 0x0A});
        REQUIRE(next_grapheme(text) == text.size());

        const auto mixed = utf8({0x41, 0x0D, 0x0A, 0x42});
        REQUIRE(cluster_lengths(mixed) == std::vector<std::size_t>{1, 2, 1});
    }

    SECTION("combining marks stay with their base") {
        const auto text = utf8({0x65, 0x0301});
        REQUIRE(next_grapheme(text) == text.size());
    }

    SECTION("emoji ZWJ family is one cluster") {
        const auto text =
            utf8({0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 0x200D, 0x1F466});
        REQUIRE(next_grapheme(text) == text.size());
    }

    SECTION("regional indicators pair up") {
        const auto one_flag = utf8({0x1F1E6, 0x1F1E7});
        REQUIRE(next_grapheme(one_flag) == one_flag.size());

        const auto two_flags = utf8({0x1F1E6, 0x1F1E7, 0x1F1E8, 0x1F1E9});
        REQUIRE(cluster_lengths(two_flags) == std::vector<std::size_t>{8, 8});

        const auto flag_plus_one = utf8({0x1F1E6, 0x1F1E7, 0x1F1E8});
        REQUIRE(cluster_lengths(flag_plus_one) ==
                std::vector<std::size_t>{8, 4});
    }

    SECTION("Indic conjuncts use GB9c") {
        const auto conjunct = utf8({0x0915, 0x094D, 0x0937});
        REQUIRE(next_grapheme(conjunct) == conjunct.size());

        const auto with_zwj = utf8({0x0915, 0x094D, 0x200D, 0x0937});
        REQUIRE(next_grapheme(with_zwj) == with_zwj.size());

        const auto linker_first = utf8({0x094D, 0x0915});
        REQUIRE(next_grapheme(linker_first) == linker_first.size());

        const auto linker_zwj = utf8({0x094D, 0x200D, 0x0915});
        REQUIRE(next_grapheme(linker_zwj) == linker_zwj.size());

        const auto linker_zwnj = utf8({0x094D, 0x200C, 0x0915});
        REQUIRE(cluster_lengths(linker_zwnj) == std::vector<std::size_t>{6, 3});

        const auto broken = utf8({0x0915, 0x094D, 0x20, 0x0937});
        REQUIRE(cluster_lengths(broken) == std::vector<std::size_t>{6, 1, 3});
    }

    SECTION("variation selectors stay with their base") {
        const auto heart = utf8({0x2764, 0xFE0F});
        REQUIRE(next_grapheme(heart) == heart.size());
    }

    SECTION("graphemes range yields clusters") {
        const auto text = utf8({0x41, 0x0301, 0x4E2D, 0x1F600});
        std::vector<std::string_view> clusters;

        for (const auto cluster : graphemes(text)) clusters.push_back(cluster);

        REQUIRE(clusters.size() == 3);
        REQUIRE(clusters[0] == std::string_view{text}.substr(0, 3));
        REQUIRE(clusters[1] == std::string_view{text}.substr(3, 3));
        REQUIRE(clusters[2] == std::string_view{text}.substr(6, 4));
    }

    SECTION("invalid bytes still make progress") {
        const auto text = bytes({0xFF, 0x41});
        REQUIRE(cluster_lengths(text) == std::vector<std::size_t>{1, 1});

        const auto maximal_subpart = bytes({0xE1, 0x80, 0x41});
        REQUIRE(cluster_lengths(maximal_subpart) ==
                std::vector<std::size_t>{2, 1});
    }
}

TEST_CASE("GraphemeBreakTest.txt conformance", "[grapheme][conformance]") {
    const std::string path =
        std::string{ANSI_DATA_DIR} + "/GraphemeBreakTest.txt";
    std::ifstream input{path};
    if (!input.good()) FAIL("cannot open " << path);

    constexpr std::string_view k_break = "\xC3\xB7";
    constexpr std::string_view k_no_break = "\xC3\x97";

    std::string line;
    std::size_t line_number = 0;
    std::size_t checked = 0;

    while (std::getline(input, line)) {
        ++line_number;

        const auto comment = line.find('#');
        if (comment != std::string::npos) line.resize(comment);

        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos) continue;
        const auto last = line.find_last_not_of(" \t\r");
        line = line.substr(first, last - first + 1);

        std::istringstream tokens{line};
        std::string token;
        std::string text;
        std::vector<std::size_t> ends;
        bool have_code_point = false;

        while (tokens >> token) {
            if (token == k_break) {
                if (have_code_point) {
                    ends.push_back(text.size());
                    have_code_point = false;
                }
            } else if (token == k_no_break) {
                continue;
            } else {
                const auto value = std::stoul(token, nullptr, 16);
                StringSink sink;
                REQUIRE(encode(static_cast<char32_t>(value), sink));
                text += sink.buf;
                have_code_point = true;
            }
        }

        if (have_code_point) ends.push_back(text.size());

        CAPTURE(line_number, line);

        std::size_t offset = 0;
        for (const std::size_t end : ends) {
            REQUIRE(end > offset);
            const auto actual =
                next_grapheme(std::string_view{text}.substr(offset));
            REQUIRE(actual == end - offset);
            offset = end;
        }

        REQUIRE(offset == text.size());
        ++checked;
    }

    CHECK(checked > 500);
}
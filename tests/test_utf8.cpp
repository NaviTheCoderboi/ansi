#include <catch2/catch_test_macros.hpp>
#include <initializer_list>
#include <random>
#include <string>
#include <string_view>

#include "ansi/sink.hpp"
#include "ansi/utf8.hpp"

using namespace ansi;

namespace {

std::string bytes(std::initializer_list<unsigned> values) {
    std::string out;
    for (const unsigned value : values) out.push_back(static_cast<char>(value));
    return out;
}

std::string encoded(char32_t cp) {
    StringSink sink;
    encode(cp, sink);
    return sink.buf;
}

}  // namespace

TEST_CASE("decode accepts every UTF-8 length", "[utf8]") {
    const struct {
        char32_t cp;
        std::size_t len;
    } cases[] = {
        {0x41, 1},  {0x7F, 1},   {0x80, 2},    {0x7FF, 2},
        {0x800, 3}, {0xFFFF, 3}, {0x10000, 4}, {0x10FFFF, 4},
    };

    for (const auto& item : cases) {
        const auto text = encoded(item.cp);
        INFO("U+" << std::hex << static_cast<unsigned>(item.cp));
        REQUIRE(text.size() == item.len);

        const auto decoded = decode(text);
        REQUIRE(decoded.ok());
        REQUIRE(decoded.cp == item.cp);
        REQUIRE(decoded.len == item.len);
    }
}

TEST_CASE("decode rejects overlongs", "[utf8]") {
    for (const auto& text : {
             bytes({0xC0, 0x80}),
             bytes({0xC1, 0xBF}),
             bytes({0xE0, 0x80, 0x80}),
             bytes({0xE0, 0x9F, 0xBF}),
             bytes({0xF0, 0x80, 0x80, 0x80}),
             bytes({0xF0, 0x8F, 0xBF, 0xBF}),
         }) {
        const auto decoded = decode(text);
        REQUIRE(decoded.status == Utf8Status::Invalid);
        REQUIRE(decoded.cp == k_replacement_character);
        REQUIRE(decoded.len == 1);
    }
}

TEST_CASE("decode rejects surrogates", "[utf8]") {
    for (const auto& text : {
             bytes({0xED, 0xA0, 0x80}),
             bytes({0xED, 0xBF, 0xBF}),
         }) {
        const auto decoded = decode(text);
        REQUIRE(decoded.status == Utf8Status::Invalid);
        REQUIRE(decoded.cp == k_replacement_character);
        REQUIRE(decoded.len == 1);
    }
}

TEST_CASE("decode rejects values above U+10FFFF", "[utf8]") {
    for (const auto& text : {
             bytes({0xF4, 0x90, 0x80, 0x80}),
             bytes({0xF5, 0x80, 0x80, 0x80}),
             bytes({0xFE}),
             bytes({0xFF}),
         }) {
        const auto decoded = decode(text);
        REQUIRE(decoded.status == Utf8Status::Invalid);
        REQUIRE(decoded.cp == k_replacement_character);
        REQUIRE(decoded.len == 1);
    }
}

TEST_CASE("decode rejects stray continuation bytes", "[utf8]") {
    for (const auto byte : {0x80u, 0x8Fu, 0xBFu}) {
        const auto text = bytes({byte});
        const auto decoded = decode(text);
        REQUIRE(decoded.status == Utf8Status::Invalid);
        REQUIRE(decoded.cp == k_replacement_character);
        REQUIRE(decoded.len == 1);
    }
}

TEST_CASE("decode uses maximal subparts", "[utf8]") {
    SECTION("bad second byte") {
        for (const auto& text : {
                 bytes({0xE1, 0x41}),
                 bytes({0xF0, 0x41}),
             }) {
            const auto decoded = decode(text);
            REQUIRE(decoded.status == Utf8Status::Invalid);
            REQUIRE(decoded.len == 1);
        }
    }

    SECTION("bad third byte") {
        const auto text = bytes({0xE1, 0x80, 0x41});
        const auto decoded = decode(text);
        REQUIRE(decoded.status == Utf8Status::Invalid);
        REQUIRE(decoded.len == 2);

        const auto rest = decode(std::string_view{text}.substr(decoded.len));
        REQUIRE(rest.ok());
        REQUIRE(rest.cp == 0x41);
    }

    SECTION("bad fourth byte") {
        const auto text = bytes({0xF0, 0x9F, 0x98, 0x41});
        const auto decoded = decode(text);
        REQUIRE(decoded.status == Utf8Status::Invalid);
        REQUIRE(decoded.len == 3);

        const auto rest = decode(std::string_view{text}.substr(decoded.len));
        REQUIRE(rest.ok());
        REQUIRE(rest.cp == 0x41);
    }
}

TEST_CASE("decode reports truncated sequences as incomplete", "[utf8]") {
    for (const auto& text : {
             bytes({0xC2}),
             bytes({0xE0}),
             bytes({0xE0, 0xA0}),
             bytes({0xE1, 0x80}),
             bytes({0xF0}),
             bytes({0xF0, 0x90}),
             bytes({0xF0, 0x90, 0x80}),
             bytes({0xF0, 0x9F, 0x98}),
         }) {
        const auto decoded = decode(text);
        REQUIRE(decoded.status == Utf8Status::Incomplete);
        REQUIRE(decoded.cp == k_replacement_character);
        REQUIRE(decoded.len == text.size());
    }
}

TEST_CASE("decode handles the empty buffer", "[utf8]") {
    const auto decoded = decode("");
    REQUIRE(decoded.status == Utf8Status::Incomplete);
    REQUIRE(decoded.len == 0);
}

TEST_CASE("decode never reads out of bounds on random bytes", "[utf8]") {
    std::mt19937 rng{0xC0FFEEu};
    std::uniform_int_distribution<int> length_dist{0, 24};
    std::uniform_int_distribution<int> byte_dist{0, 255};

    for (int iteration = 0; iteration < 20000; ++iteration) {
        std::string text;
        const int length = length_dist(rng);
        for (int i = 0; i < length; ++i)
            text.push_back(static_cast<char>(byte_dist(rng)));

        std::size_t offset = 0;
        while (offset < text.size()) {
            const auto decoded = decode(std::string_view{text}.substr(offset));

            REQUIRE(decoded.len > 0);
            REQUIRE(offset + decoded.len <= text.size());

            if (decoded.status == Utf8Status::Ok) {
                REQUIRE(decoded.cp <= 0x10FFFF);
                REQUIRE(!(decoded.cp >= 0xD800 && decoded.cp <= 0xDFFF));

                const auto round_trip = encoded(decoded.cp);
                REQUIRE(round_trip.size() == decoded.len);

                const auto again = decode(round_trip);
                REQUIRE(again.ok());
                REQUIRE(again.cp == decoded.cp);
            } else if (decoded.status == Utf8Status::Incomplete) {
                REQUIRE(offset + decoded.len == text.size());
            }

            offset += decoded.len;
        }
    }
}

TEST_CASE("encode writes UTF-8 and replaces invalid code points", "[utf8]") {
    StringSink sink;

    REQUIRE(encode(0x41, sink));
    REQUIRE(sink.buf == "A");

    sink.buf.clear();
    REQUIRE(encode(0x4E2D, sink));
    REQUIRE(sink.buf == "\xE4\xB8\xAD");

    sink.buf.clear();
    REQUIRE_FALSE(encode(0xD800, sink));
    REQUIRE(sink.buf == "\xEF\xBF\xBD");

    sink.buf.clear();
    REQUIRE_FALSE(encode(0x110000, sink));
    REQUIRE(sink.buf == "\xEF\xBF\xBD");
}
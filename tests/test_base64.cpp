#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

#include "ansi/base64.hpp"
#include "ansi/sink.hpp"

using namespace ansi;

TEST_CASE("Base64 encodes the RFC 4648 vectors", "[base64]") {
    REQUIRE(base64_encode("") == "");
    REQUIRE(base64_encode("f") == "Zg==");
    REQUIRE(base64_encode("fo") == "Zm8=");
    REQUIRE(base64_encode("foo") == "Zm9v");
    REQUIRE(base64_encode("foob") == "Zm9vYg==");
    REQUIRE(base64_encode("fooba") == "Zm9vYmE=");
    REQUIRE(base64_encode("foobar") == "Zm9vYmFy");
}

TEST_CASE("Base64 encodes arbitrary bytes", "[base64]") {
    const char bytes[] = {'\x00', '\xFF', '\x10'};
    REQUIRE(base64_encode(std::string_view{bytes, 3}) == "AP8Q");

    StringSink sink;
    base64_encode(sink, std::string_view{bytes, 3});
    REQUIRE(sink.buf == "AP8Q");
}

TEST_CASE("Base64 decodes the RFC 4648 vectors", "[base64]") {
    REQUIRE(base64_decode("") == std::string{});
    REQUIRE(base64_decode("Zg==") == std::string{"f"});
    REQUIRE(base64_decode("Zm8=") == std::string{"fo"});
    REQUIRE(base64_decode("Zm9v") == std::string{"foo"});
    REQUIRE(base64_decode("Zm9vYg==") == std::string{"foob"});
    REQUIRE(base64_decode("Zm9vYmE=") == std::string{"fooba"});
    REQUIRE(base64_decode("Zm9vYmFy") == std::string{"foobar"});
}

TEST_CASE("Base64 round trips binary data", "[base64]") {
    std::string data;

    for (int i = 0; i < 256; ++i) data.push_back(static_cast<char>(i));

    const std::string encoded = base64_encode(data);
    const auto decoded = base64_decode(encoded);

    REQUIRE(decoded.has_value());
    REQUIRE(*decoded == data);
}

TEST_CASE("Base64 rejects malformed input", "[base64]") {
    REQUIRE_FALSE(base64_decode("A").has_value());
    REQUIRE_FALSE(base64_decode("AA").has_value());
    REQUIRE_FALSE(base64_decode("AAA").has_value());
    REQUIRE_FALSE(base64_decode("AAAAA").has_value());
    REQUIRE_FALSE(base64_decode("A===").has_value());
    REQUIRE_FALSE(base64_decode("=AAA").has_value());
    REQUIRE_FALSE(base64_decode("AA=A").has_value());
    REQUIRE_FALSE(base64_decode("!!!!").has_value());
    REQUIRE_FALSE(base64_decode("AAAA====").has_value());
    REQUIRE_FALSE(base64_decode("Zg==Zg==").has_value());
}

TEST_CASE("Base64 rejects non-canonical pad bits", "[base64]") {
    REQUIRE_FALSE(base64_decode("AB==").has_value());
    REQUIRE_FALSE(base64_decode("AAB=").has_value());

    REQUIRE(base64_decode("AA==") == std::string{"\x00", 1});
    REQUIRE(base64_decode("AAA=") == std::string{"\x00\x00", 2});
}

TEST_CASE("Base64 sink decoding writes only on success", "[base64]") {
    StringSink sink;

    REQUIRE(base64_decode(sink, "Zm9v"));
    REQUIRE(sink.buf == "foo");

    sink.buf.clear();

    REQUIRE_FALSE(base64_decode(sink, "!!!!"));
    REQUIRE(sink.buf.empty());
}

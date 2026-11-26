#include <catch2/catch_test_macros.hpp>

#include <string>

#include "ansi/osc.hpp"
#include "ansi/sink.hpp"

using namespace ansi;

TEST_CASE("OSC titles use the expected selectors", "[osc]") {
    StringSink sink;

    set_title(sink, "hello");
    REQUIRE(sink.buf == "\x1b]2;hello\x1b\\");

    sink.buf.clear();
    set_icon_name(sink, "icon");
    REQUIRE(sink.buf == "\x1b]1;icon\x1b\\");

    sink.buf.clear();
    set_title_and_icon(sink, "both");
    REQUIRE(sink.buf == "\x1b]0;both\x1b\\");
}

TEST_CASE("OSC titles support the BEL terminator", "[osc]") {
    StringSink sink;

    set_title(sink, "hello", OscTerminator::Bel);
    REQUIRE(sink.buf == "\x1b]2;hello\x07");

    sink.buf.clear();
    hyperlink(sink, "https://example.test", {}, OscTerminator::Bel);
    REQUIRE(sink.buf == "\x1b]8;;https://example.test\x07");

    sink.buf.clear();
    hyperlink_close(sink, OscTerminator::Bel);
    REQUIRE(sink.buf == "\x1b]8;;\x07");
}

TEST_CASE("OSC titles sanitize control bytes", "[osc]") {
    StringSink sink;

    set_title(sink, "a\x1b]0;bad\ab");
    REQUIRE(sink.buf == "\x1b]2;a ]0;bad b\x1b\\");

    sink.buf.clear();
    set_title(sink, std::string_view{"x\n\x7Fy", 4});
    REQUIRE(sink.buf == "\x1b]2;x  y\x1b\\");
}

TEST_CASE("OSC 8 hyperlinks carry parameters and URIs", "[osc]") {
    StringSink sink;

    REQUIRE(hyperlink(sink, "https://example.test", "id=42"));
    REQUIRE(sink.buf == "\x1b]8;id=42;https://example.test\x1b\\");

    sink.buf.clear();
    hyperlink_close(sink);
    REQUIRE(sink.buf == "\x1b]8;;\x1b\\");
}

TEST_CASE("OSC 8 hyperlinks reject injection", "[osc]") {
    StringSink sink;

    REQUIRE_FALSE(hyperlink(sink, ""));
    REQUIRE_FALSE(hyperlink(sink, "https://example.test/\x1b"));
    REQUIRE_FALSE(hyperlink(sink, "https://example.test/\x07"));
    REQUIRE_FALSE(hyperlink(sink, "https://example.test/\n"));
    REQUIRE_FALSE(hyperlink(sink, "https://example.test", "id=1;2"));
    REQUIRE_FALSE(hyperlink(sink, "https://example.test", "id=1\x1b"));

    REQUIRE(sink.buf.empty());
}

TEST_CASE("OSC 52 clipboard copies base64 text", "[osc]") {
    StringSink sink;

    REQUIRE(clipboard_copy(sink, "hello"));
    REQUIRE(sink.buf == "\x1b]52;c;aGVsbG8=\x1b\\");

    sink.buf.clear();
    REQUIRE(clipboard_copy(sink, "hello", 'p'));
    REQUIRE(sink.buf == "\x1b]52;p;aGVsbG8=\x1b\\");

    sink.buf.clear();
    REQUIRE(clipboard_copy(sink, "hello", '3', OscTerminator::Bel));
    REQUIRE(sink.buf == "\x1b]52;3;aGVsbG8=\x07");
}

TEST_CASE("OSC 52 clipboard rejects invalid selections", "[osc]") {
    StringSink sink;

    REQUIRE_FALSE(clipboard_copy(sink, "hello", 'x'));
    REQUIRE_FALSE(clipboard_copy(sink, "hello", '8'));
    REQUIRE_FALSE(clipboard_query(sink, 'z'));

    REQUIRE(sink.buf.empty());
}

TEST_CASE("OSC 52 clipboard query uses '?'", "[osc]") {
    StringSink sink;

    REQUIRE(clipboard_query(sink));
    REQUIRE(sink.buf == "\x1b]52;c;?\x1b\\");

    sink.buf.clear();
    REQUIRE(clipboard_query(sink, 's', OscTerminator::Bel));
    REQUIRE(sink.buf == "\x1b]52;s;?\x07");
}

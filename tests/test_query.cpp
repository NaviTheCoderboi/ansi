#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

#include "ansi/parser.hpp"
#include "ansi/query.hpp"
#include "ansi/sink.hpp"

using namespace ansi;

namespace {

void feed(QueryCollector& collector, std::string_view text) {
    Parser<QueryCollector&> parser{collector};
    parser.feed(text);
}

}  // namespace

TEST_CASE("Query emitters use the expected sequences", "[query]") {
    StringSink sink;

    query_da1(sink);
    REQUIRE(sink.buf == "\x1b[c");

    sink.buf.clear();
    query_da2(sink);
    REQUIRE(sink.buf == "\x1b[>c");

    sink.buf.clear();
    query_xtversion(sink);
    REQUIRE(sink.buf == "\x1b[>0q");

    sink.buf.clear();
    query_decrqm(sink, 25);
    REQUIRE(sink.buf == "\x1b[?25$p");

    sink.buf.clear();
    query_decrqm(sink, 4, false);
    REQUIRE(sink.buf == "\x1b[4$p");

    sink.buf.clear();
    query_kitty_keyboard(sink);
    REQUIRE(sink.buf == "\x1b[?u");

    sink.buf.clear();
    query_features(sink);
    REQUIRE(sink.buf == "\x1b[>0q\x1b[?u\x1b[>c\x1b[c");
}

TEST_CASE("Decode DA1 and DA2 replies", "[query]") {
    QueryCollector collector;

    feed(collector, "\x1b[?62;22c");
    REQUIRE(collector.complete());
    REQUIRE(collector.da1().has_value());
    REQUIRE(collector.da1()->attributes ==
            std::vector<std::uint32_t>{62, 22});
    REQUIRE(collector.da1()->has(62));
    REQUIRE_FALSE(collector.da1()->has(1));

    collector.reset();

    feed(collector, "\x1b[>1;10;0c");
    REQUIRE(collector.da2().has_value());
    REQUIRE(collector.da2()->terminal_type == 1);
    REQUIRE(collector.da2()->firmware_version == 10);
    REQUIRE(collector.da2()->rom_cartridge == 0);
    REQUIRE_FALSE(collector.complete());
}

TEST_CASE("Decode XTVERSION replies from DCS", "[query]") {
    QueryCollector collector;

    feed(collector, "\x1bP>|XTerm(370)\x1b\\");
    REQUIRE(collector.xtversion().has_value());
    REQUIRE(collector.xtversion()->text == "XTerm(370)");
    REQUIRE(collector.supports_xtversion());
    REQUIRE_FALSE(collector.complete());
}

TEST_CASE("Decode DECRQM replies", "[query]") {
    QueryCollector collector;

    feed(collector, "\x1b[?2026;1$y");
    REQUIRE(collector.decrqm().size() == 1);
    REQUIRE(collector.decrqm()[0].mode == 2026);
    REQUIRE(collector.decrqm()[0].private_mode);
    REQUIRE(collector.decrqm()[0].state == DecrqmState::Set);

    feed(collector, "\x1b[4;2$y");
    REQUIRE(collector.decrqm().size() == 2);
    REQUIRE_FALSE(collector.decrqm()[1].private_mode);
    REQUIRE(collector.decrqm()[1].state == DecrqmState::Reset);

    feed(collector, "\x1b[?9999;0$y");
    REQUIRE(collector.decrqm()[2].state == DecrqmState::NotRecognized);

    feed(collector, "\x1b[?25;3$y");
    REQUIRE(collector.decrqm()[3].state == DecrqmState::PermanentlySet);

    feed(collector, "\x1b[?25;4$y");
    REQUIRE(collector.decrqm()[4].state == DecrqmState::PermanentlyReset);

    feed(collector, "\x1b[?25;9$y");
    REQUIRE(collector.decrqm()[5].state == DecrqmState::Unknown);
}

TEST_CASE("Decode kitty keyboard query replies", "[query]") {
    QueryCollector collector;

    feed(collector, "\x1b[?5u");
    REQUIRE(collector.kitty_keyboard().has_value());
    REQUIRE(collector.kitty_keyboard()->flags == 5);
    REQUIRE(collector.supports_kitty_keyboard());
}

TEST_CASE("Query replies survive split feeds", "[query]") {
    QueryCollector collector;
    Parser<QueryCollector&> parser{collector};

    parser.feed("\x1bP>|kitty(");
    REQUIRE_FALSE(collector.xtversion().has_value());

    parser.feed("0.31.0)");
    REQUIRE_FALSE(collector.xtversion().has_value());

    parser.feed("\x1b");
    REQUIRE(collector.xtversion().has_value());
    REQUIRE(collector.xtversion()->text == "kitty(0.31.0)");

    parser.feed("\\");
    REQUIRE(collector.xtversion()->text == "kitty(0.31.0)");

    parser.feed("\x1b[?");
    parser.feed("7u");
    REQUIRE(collector.kitty_keyboard().has_value());
    REQUIRE(collector.kitty_keyboard()->flags == 7);

    parser.feed("\x1b[?62;");
    REQUIRE_FALSE(collector.complete());

    parser.feed("4c");
    REQUIRE(collector.complete());
    REQUIRE(collector.da1()->attributes == std::vector<std::uint32_t>{62, 4});
}

TEST_CASE("The DA1 barrier marks unsupported queries", "[query]") {
    QueryCollector supported;

    feed(supported, "\x1bP>|XTerm(370)\x1b\\");
    feed(supported, "\x1b[?31u");
    feed(supported, "\x1b[>1;10;0c");
    feed(supported, "\x1b[?62;22c");

    REQUIRE(supported.complete());
    REQUIRE(supported.supports_xtversion());
    REQUIRE(supported.supports_kitty_keyboard());
    REQUIRE(supported.da2().has_value());

    QueryCollector unsupported;
    feed(unsupported, "\x1b[?62;22c");

    REQUIRE(unsupported.complete());
    REQUIRE_FALSE(unsupported.supports_xtversion());
    REQUIRE_FALSE(unsupported.supports_kitty_keyboard());
}

TEST_CASE("Non-query events are ignored", "[query]") {
    QueryCollector collector;

    feed(collector, "hello\x1b[31m\x1b]0;title\x07");

    REQUIRE_FALSE(collector.complete());
    REQUIRE_FALSE(collector.xtversion().has_value());
    REQUIRE_FALSE(collector.da1().has_value());
    REQUIRE_FALSE(collector.da2().has_value());
    REQUIRE(collector.decrqm().empty());
}

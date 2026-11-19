#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "ansi/parser.hpp"
#include "text_test_util.hpp"

using namespace ansi;

namespace {

struct OwnedPrint {
    std::string text;

    friend bool operator==(const OwnedPrint&, const OwnedPrint&) = default;
};

struct OwnedExecute {
    std::uint8_t c0;

    friend bool operator==(const OwnedExecute&, const OwnedExecute&) = default;
};

struct OwnedOsc {
    std::string payload;

    friend bool operator==(const OwnedOsc&, const OwnedOsc&) = default;
};

struct OwnedDcs {
    CsiParams params;
    Intermediates intermediates;
    char private_marker;
    char final;
    std::string payload;

    friend bool operator==(const OwnedDcs&, const OwnedDcs&) = default;
};

struct OwnedSs3 {
    char final;

    friend bool operator==(const OwnedSs3&, const OwnedSs3&) = default;
};

using CapturedEvent = std::variant<OwnedPrint, OwnedExecute, Csi, Esc, OwnedOsc,
                                   OwnedDcs, OwnedSs3>;

class EventCollector {
   public:
    void operator()(const Event& event) {
        std::visit(
            [this](const auto& value) {
                using Value = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<Value, Print>) {
                    events.emplace_back(OwnedPrint{std::string{value.text}});
                } else if constexpr (std::is_same_v<Value, Execute>) {
                    events.emplace_back(OwnedExecute{value.c0});
                } else if constexpr (std::is_same_v<Value, Csi>) {
                    events.emplace_back(value);
                } else if constexpr (std::is_same_v<Value, Esc>) {
                    events.emplace_back(value);
                } else if constexpr (std::is_same_v<Value, Osc>) {
                    events.emplace_back(OwnedOsc{std::string{value.payload}});
                } else if constexpr (std::is_same_v<Value, Dcs>) {
                    events.emplace_back(OwnedDcs{
                        value.params, value.intermediates, value.private_marker,
                        value.final, std::string{value.payload}});
                } else if constexpr (std::is_same_v<Value, Ss3>) {
                    events.emplace_back(OwnedSs3{value.final});
                }
            },
            event);
    }

    std::vector<CapturedEvent> events;
};

std::vector<CapturedEvent> parse(std::string_view input) {
    EventCollector collector;
    Parser<EventCollector&> parser{collector};
    parser.feed(input);

    return std::move(collector.events);
}

// The parser groups consecutive printable bytes into one Print event, so a
// different feed boundary can split a run into several Print events.  Merge
// adjacent Print events before comparing event streams.
std::vector<CapturedEvent> normalized(std::vector<CapturedEvent> events) {
    std::vector<CapturedEvent> out;
    out.reserve(events.size());

    for (auto& event : events) {
        if (auto* print = std::get_if<OwnedPrint>(&event)) {
            if (!out.empty()) {
                if (auto* last = std::get_if<OwnedPrint>(&out.back())) {
                    last->text += print->text;

                    continue;
                }
            }
        }

        out.push_back(std::move(event));
    }

    return out;
}

}  // namespace

TEST_CASE("Parser emits printable text and C0 controls", "[parser]") {
    const auto events = parse("a\nb\tc\x7F");

    REQUIRE(events.size() == 5);
    REQUIRE(std::get<OwnedPrint>(events[0]).text == "a");
    REQUIRE(std::get<OwnedExecute>(events[1]).c0 == 0x0A);
    REQUIRE(std::get<OwnedPrint>(events[2]).text == "b");
    REQUIRE(std::get<OwnedExecute>(events[3]).c0 == 0x09);
    REQUIRE(std::get<OwnedPrint>(events[4]).text == "c");
}

TEST_CASE("Parser handles UTF-8 across feeds", "[parser]") {
    EventCollector collector;
    Parser<EventCollector&> parser{collector};

    parser.feed("\xE4");
    REQUIRE(parser.pending());

    parser.feed("\xB8\xAD");
    REQUIRE_FALSE(parser.pending());
    REQUIRE(collector.events.size() == 1);
    REQUIRE(std::get<OwnedPrint>(collector.events[0]).text == "\xE4\xB8\xAD");
}

TEST_CASE("Parser replaces invalid UTF-8", "[parser]") {
    const auto events = parse(
        "\xE4\xB8\xAD\xFF"
        "A");

    REQUIRE(events.size() == 3);
    REQUIRE(std::get<OwnedPrint>(events[0]).text == "\xE4\xB8\xAD");
    REQUIRE(std::get<OwnedPrint>(events[1]).text == "\xEF\xBF\xBD");
    REQUIRE(std::get<OwnedPrint>(events[2]).text == "A");
}

TEST_CASE("Parser emits escape sequences", "[parser]") {
    const auto events = parse("\x1b(0");

    REQUIRE(events.size() == 1);

    const auto& event = std::get<Esc>(events[0]);
    REQUIRE(event.intermediates.view() == "(");
    REQUIRE(event.final == '0');
}

TEST_CASE("Parser emits CSI sequences", "[parser]") {
    SECTION("Without parameters") {
        const auto events = parse("\x1b[m");

        REQUIRE(events.size() == 1);
        REQUIRE(std::get<Csi>(events[0]).params.empty());
        REQUIRE(std::get<Csi>(events[0]).final == 'm');
    }

    SECTION("With numeric parameters") {
        const auto events = parse("\x1b[1;31m");

        REQUIRE(events.size() == 1);

        const auto& event = std::get<Csi>(events[0]);
        REQUIRE(event.params.size() == 2);
        REQUIRE(event.params[0] == 1);
        REQUIRE(event.params[1] == 31);
        REQUIRE(event.final == 'm');
    }

    SECTION("With a colon separator") {
        const auto events = parse("\x1b[4:3m");

        REQUIRE(events.size() == 1);

        const auto& event = std::get<Csi>(events[0]);
        REQUIRE(event.params.size() == 2);
        REQUIRE(event.params[0] == 4);
        REQUIRE(event.params[1] == 3);
        REQUIRE(event.params.colon_before(1));
    }

    SECTION("With a private marker and intermediates") {
        const auto events = parse("\x1b[?1$p");

        REQUIRE(events.size() == 1);

        const auto& event = std::get<Csi>(events[0]);
        REQUIRE(event.private_marker == '?');
        REQUIRE(event.params[0] == 1);
        REQUIRE(event.intermediates.view() == "$");
        REQUIRE(event.final == 'p');
    }

    SECTION("With an overflowing numeric parameter") {
        const auto events = parse("\x1b[4294967296m");

        REQUIRE(events.size() == 1);
        REQUIRE(std::get<Csi>(events[0]).params[0] ==
                std::numeric_limits<std::uint32_t>::max());
    }
}

TEST_CASE("Parser ignores sequences that exceed their limits", "[parser]") {
    SECTION("Too many CSI parameters") {
        const auto events = parse("\x1b[0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0;0m");

        REQUIRE(events.empty());
    }

    SECTION("Too many CSI intermediates") {
        const auto events = parse("\x1b[1$$$p");

        REQUIRE(events.empty());
    }

    SECTION("Too many ESC intermediates") {
        const auto events = parse("\x1b(()*X");

        REQUIRE(events.empty());
    }
}

TEST_CASE("Parser emits OSC payloads", "[parser]") {
    SECTION("Bell terminator") {
        const auto events = parse("\x1b]0;title\x07");

        REQUIRE(events.size() == 1);
        REQUIRE(std::get<OwnedOsc>(events[0]).payload == "0;title");
    }

    SECTION("String terminator") {
        const auto events = parse("\x1b]0;title\x1b\\");

        REQUIRE(events.size() == 1);
        REQUIRE(std::get<OwnedOsc>(events[0]).payload == "0;title");
    }

    SECTION("String terminator split across feeds") {
        EventCollector collector;
        Parser<EventCollector&> parser{collector};

        parser.feed("\x1b]0;title\x1b");
        REQUIRE(collector.events.size() == 1);

        parser.feed("\\");
        REQUIRE(collector.events.size() == 1);
        REQUIRE(std::get<OwnedOsc>(collector.events[0]).payload == "0;title");
    }
}

TEST_CASE("Parser limits OSC payload size", "[parser]") {
    SECTION("Maximum payload is emitted") {
        EventCollector collector;
        Parser<EventCollector&, 4> parser{collector};

        parser.feed("\x1b]1234\x07");

        REQUIRE(collector.events.size() == 1);
        REQUIRE(std::get<OwnedOsc>(collector.events[0]).payload == "1234");
    }

    SECTION("Overflowing payload is discarded") {
        EventCollector collector;
        Parser<EventCollector&, 4> parser{collector};

        parser.feed("\x1b]12345\x07");

        REQUIRE(collector.events.empty());
    }
}

TEST_CASE("Parser emits DCS payloads", "[parser]") {
    SECTION("XTVERSION form") {
        const auto events = parse("\x1bP>|XTerm(370)\x1b\\");

        REQUIRE(events.size() == 1);

        const auto& dcs = std::get<OwnedDcs>(events[0]);
        REQUIRE(dcs.private_marker == '>');
        REQUIRE(dcs.final == '|');
        REQUIRE(dcs.params.empty());
        REQUIRE(dcs.intermediates.view().empty());
        REQUIRE(dcs.payload == "XTerm(370)");
    }

    SECTION("Parameters, intermediates and final byte") {
        const auto events = parse("\x1bP1;2$qdata\x1b\\");

        REQUIRE(events.size() == 1);

        const auto& dcs = std::get<OwnedDcs>(events[0]);
        REQUIRE(dcs.params.size() == 2);
        REQUIRE(dcs.params[0] == 1);
        REQUIRE(dcs.params[1] == 2);
        REQUIRE(dcs.intermediates.view() == "$");
        REQUIRE(dcs.final == 'q');
        REQUIRE(dcs.payload == "data");
    }

    SECTION("String terminator split across feeds") {
        EventCollector collector;
        Parser<EventCollector&> parser{collector};

        parser.feed("\x1bP>|kitty(");
        REQUIRE(collector.events.empty());

        parser.feed("0.31)");
        REQUIRE(collector.events.empty());

        parser.feed("\x1b");
        REQUIRE(collector.events.size() == 1);
        REQUIRE(std::get<OwnedDcs>(collector.events[0]).payload ==
                "kitty(0.31)");

        parser.feed("\\");
        REQUIRE(collector.events.size() == 1);
    }

    SECTION("Payload limit") {
        EventCollector collector;
        Parser<EventCollector&, 4096, 4> parser{collector};

        parser.feed("\x1bPq1234\x1b\\");
        REQUIRE(collector.events.size() == 1);
        REQUIRE(std::get<OwnedDcs>(collector.events[0]).payload == "1234");

        collector.events.clear();
        parser.feed("\x1bPq12345\x1b\\");
        REQUIRE(collector.events.empty());
    }
}

TEST_CASE("Parser emits SS3 keys", "[parser]") {
    const auto events = parse("\x1bOP\x1bOA");

    REQUIRE(events.size() == 2);
    REQUIRE(std::get<OwnedSs3>(events[0]).final == 'P');
    REQUIRE(std::get<OwnedSs3>(events[1]).final == 'A');

    EventCollector collector;
    Parser<EventCollector&> parser{collector};

    parser.feed("\x1bO");
    REQUIRE(parser.pending());
    REQUIRE(collector.events.empty());

    parser.feed("P");
    REQUIRE(collector.events.size() == 1);
    REQUIRE(std::get<OwnedSs3>(collector.events[0]).final == 'P');
}

TEST_CASE("InputParser preserves DEL", "[parser]") {
    EventCollector collector;
    InputParser<EventCollector&> parser{collector};

    parser.feed("\x7F");

    REQUIRE(collector.events.size() == 1);
    REQUIRE(std::get<OwnedExecute>(collector.events[0]).c0 == 0x7F);
}

TEST_CASE("CAN and SUB abort DCS strings", "[parser]") {
    SECTION("DCS") {
        const auto events = parse("\x1bPqdata\x1A");

        REQUIRE(events.size() == 1);
        REQUIRE(std::get<OwnedExecute>(events[0]).c0 == 0x1A);
    }
}

TEST_CASE("Parser aborts sequences on CAN and SUB", "[parser]") {
    SECTION("CAN") {
        const auto events = parse("\x1b[31\x18m");

        REQUIRE(events.size() == 2);
        REQUIRE(std::get<OwnedExecute>(events[0]).c0 == 0x18);
        REQUIRE(std::get<OwnedPrint>(events[1]).text == "m");
    }

    SECTION("SUB") {
        const auto events = parse("\x1b[31\x1Am");

        REQUIRE(events.size() == 2);
        REQUIRE(std::get<OwnedExecute>(events[0]).c0 == 0x1A);
        REQUIRE(std::get<OwnedPrint>(events[1]).text == "m");
    }
}

TEST_CASE("Parser preserves state across C0 controls", "[parser]") {
    const auto events = parse("\x1b[\n31m");

    REQUIRE(events.size() == 2);
    REQUIRE(std::get<OwnedExecute>(events[0]).c0 == 0x0A);
    REQUIRE(std::get<Csi>(events[1]).params[0] == 31);
    REQUIRE(std::get<Csi>(events[1]).final == 'm');
}

TEST_CASE("Parser tracks and resets pending state", "[parser]") {
    EventCollector collector;
    Parser<EventCollector&> parser{collector};

    REQUIRE(parser.state() == State::Ground);
    REQUIRE_FALSE(parser.pending());

    parser.feed("\x1b[");
    REQUIRE(parser.state() == State::CsiEntry);
    REQUIRE(parser.pending());

    parser.reset();
    REQUIRE(parser.state() == State::Ground);
    REQUIRE_FALSE(parser.pending());

    parser.feed("\xE4");
    REQUIRE(parser.pending());

    parser.reset();
    REQUIRE_FALSE(parser.pending());
}

TEST_CASE("Parser accepts byte spans", "[parser]") {
    const std::array<std::byte, 2> bytes{
        static_cast<std::byte>(0x1B),
        static_cast<std::byte>('A'),
    };

    EventCollector collector;
    Parser<EventCollector&> parser{collector};

    parser.feed(std::span<const std::byte>{bytes});

    REQUIRE(collector.events.size() == 1);
    REQUIRE(std::get<Esc>(collector.events[0]).final == 'A');
}

TEST_CASE("Parser events are independent of feed boundaries", "[parser]") {
    const std::string_view input =
        "a\xE4\xB8\xAD\x1b[31;1mZ\x1b]8;;https://example.test\x1b\\"
        "\x1bP>|XTerm(370)\x1b\\\x1bOP\r\x1b[<0;1;2M";

    EventCollector whole;
    Parser<EventCollector&> whole_parser{whole};
    whole_parser.feed(input);

    for (std::size_t split = 0; split <= input.size(); ++split) {
        EventCollector collector;
        Parser<EventCollector&> parser{collector};

        parser.feed(input.substr(0, split));
        parser.feed(input.substr(split));

        INFO("split = " << split);
        REQUIRE(normalized(collector.events) == normalized(whole.events));
    }

    EventCollector bytewise;
    Parser<EventCollector&> bytewise_parser{bytewise};

    for (std::size_t i = 0; i < input.size(); ++i)
        bytewise_parser.feed(input.substr(i, 1));

    REQUIRE(normalized(bytewise.events) == normalized(whole.events));
}

TEST_CASE("Parser survives random bytes and matches split feeds",
          "[parser][fuzz]") {
    text_test::Rng rng{0x5EED1234};

    for (int iteration = 0; iteration < 300; ++iteration) {
        std::string input;
        const int length = rng.range(0, 200);

        for (int i = 0; i < length; ++i) {
            switch (rng.range(0, 5)) {
                case 0:
                    input.push_back('\x1b');
                    break;
                case 1:
                    input.push_back(static_cast<char>(rng.range(0, 0x1F)));
                    break;
                default:
                    input.push_back(static_cast<char>(rng.range(0, 0xFF)));
                    break;
            }
        }

        EventCollector whole;
        Parser<EventCollector&> whole_parser{whole};
        whole_parser.feed(input);

        EventCollector split;
        Parser<EventCollector&> split_parser{split};

        std::size_t position = 0;

        while (position < input.size()) {
            const std::size_t requested =
                static_cast<std::size_t>(rng.range(1, 7));
            const std::size_t count =
                std::min(requested, input.size() - position);

            split_parser.feed(std::string_view{input}.substr(position, count));
            position += count;
        }

        REQUIRE(normalized(split.events) == normalized(whole.events));
    }
}

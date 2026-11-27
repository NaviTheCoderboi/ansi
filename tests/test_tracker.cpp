#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/style.hpp"
#include "ansi/tracker.hpp"
#include "text_test_util.hpp"

using namespace ansi;

TEST_CASE("Tracker starts in the default style", "[tracker]") {
    Tracker tracker;

    REQUIRE(tracker.style() == Style{});
    REQUIRE_FALSE(tracker.link_open());
    REQUIRE(tracker.link().empty());
    REQUIRE(tracker.link_parameters().empty());
}

TEST_CASE("Tracker parses basic SGR attributes", "[tracker]") {
    const auto tracker = text_test::track("\x1b[1;2;3;4;5;7;8;9m");
    const auto& style = tracker.style();

    REQUIRE(has(style.attrs, Attr::Bold));
    REQUIRE(has(style.attrs, Attr::Faint));
    REQUIRE(has(style.attrs, Attr::Italic));
    REQUIRE(has(style.attrs, Attr::Blink));
    REQUIRE(has(style.attrs, Attr::Reverse));
    REQUIRE(has(style.attrs, Attr::Conceal));
    REQUIRE(has(style.attrs, Attr::Strike));
    REQUIRE(style.underline == UnderlineStyle::Single);
}

TEST_CASE("Tracker parses underline styles", "[tracker]") {
    REQUIRE(text_test::track("\x1b[4m").style().underline ==
            UnderlineStyle::Single);
    REQUIRE(text_test::track("\x1b[4:0m").style().underline ==
            UnderlineStyle::None);
    REQUIRE(text_test::track("\x1b[4:1m").style().underline ==
            UnderlineStyle::Single);
    REQUIRE(text_test::track("\x1b[4:2m").style().underline ==
            UnderlineStyle::Double);
    REQUIRE(text_test::track("\x1b[4:3m").style().underline ==
            UnderlineStyle::Curly);
    REQUIRE(text_test::track("\x1b[4:4m").style().underline ==
            UnderlineStyle::Dotted);
    REQUIRE(text_test::track("\x1b[4:5m").style().underline ==
            UnderlineStyle::Dashed);
    REQUIRE(text_test::track("\x1b[21m").style().underline ==
            UnderlineStyle::Double);
    REQUIRE(text_test::track("\x1b[4m\x1b[24m").style().underline ==
            UnderlineStyle::None);
}

TEST_CASE("Tracker parses basic colors", "[tracker]") {
    REQUIRE(text_test::track("\x1b[31m").style().fg == colors::red);
    REQUIRE(text_test::track("\x1b[91m").style().fg == colors::bright_red);
    REQUIRE(text_test::track("\x1b[44m").style().bg == colors::blue);
    REQUIRE(text_test::track("\x1b[104m").style().bg == colors::bright_blue);
}

TEST_CASE("Tracker parses indexed colors in both forms", "[tracker]") {
    REQUIRE(text_test::track("\x1b[38;5;200m").style().fg ==
            Color::indexed(200));
    REQUIRE(text_test::track("\x1b[38:5:200m").style().fg ==
            Color::indexed(200));

    REQUIRE(text_test::track("\x1b[48;5;42m").style().bg == Color::indexed(42));
    REQUIRE(text_test::track("\x1b[48:5:42m").style().bg == Color::indexed(42));

    REQUIRE(text_test::track("\x1b[58;5;7m").style().underline_color ==
            Color::indexed(7));
    REQUIRE(text_test::track("\x1b[58:5:7m").style().underline_color ==
            Color::indexed(7));
}

TEST_CASE("Tracker parses RGB colors in both forms", "[tracker]") {
    REQUIRE(text_test::track("\x1b[38;2;1;2;3m").style().fg ==
            Color::rgb(1, 2, 3));
    REQUIRE(text_test::track("\x1b[38:2:1:2:3m").style().fg ==
            Color::rgb(1, 2, 3));
    REQUIRE(text_test::track("\x1b[38:2::1:2:3m").style().fg ==
            Color::rgb(1, 2, 3));
    REQUIRE(text_test::track("\x1b[38:2:0:1:2:3m").style().fg ==
            Color::rgb(1, 2, 3));

    REQUIRE(text_test::track("\x1b[48;2;4;5;6m").style().bg ==
            Color::rgb(4, 5, 6));
    REQUIRE(text_test::track("\x1b[48:2:4:5:6m").style().bg ==
            Color::rgb(4, 5, 6));

    REQUIRE(text_test::track("\x1b[58;2;7;8;9m").style().underline_color ==
            Color::rgb(7, 8, 9));
}

TEST_CASE("Tracker separates RGB colors from following SGR codes",
          "[tracker]") {
    const auto tracker = text_test::track("\x1b[38;2;10;20;30;48;5;42m");

    REQUIRE(tracker.style().fg == Color::rgb(10, 20, 30));
    REQUIRE(tracker.style().bg == Color::indexed(42));
}

TEST_CASE("Tracker resets attributes and colors", "[tracker]") {
    REQUIRE(text_test::track("\x1b[1;3;31m\x1b[0m").style() == Style{});
    REQUIRE(text_test::track("\x1b[1;3;31m\x1b[m").style() == Style{});

    const auto tracker =
        text_test::track("\x1b[1;2;3;5;7;8;9m\x1b[22;23;25;27;28;29m");
    REQUIRE(tracker.style() == Style{});

    const auto colors_tracker =
        text_test::track("\x1b[31;42;58;5;7m\x1b[39;49;59m");
    REQUIRE(colors_tracker.style() == Style{});
}

TEST_CASE("Tracker tracks OSC 8 hyperlink state", "[tracker]") {
    const auto open =
        text_test::track("\x1b]8;id=42;https://example.test\x1b\\");

    REQUIRE(open.link_open());
    REQUIRE(open.link() == "https://example.test");
    REQUIRE(open.link_parameters() == "id=42");

    const auto closed = text_test::track(
        "\x1b]8;id=42;https://example.test\x1b\\\x1b]8;;\x1b\\");

    REQUIRE_FALSE(closed.link_open());
    REQUIRE(closed.link().empty());
    REQUIRE(closed.link_parameters().empty());
}

TEST_CASE("Tracker replaces an open OSC 8 hyperlink", "[tracker]") {
    const auto tracker =
        text_test::track("\x1b]8;;one\x1b\\\x1b]8;id=2;two\x1b\\");

    REQUIRE(tracker.link_open());
    REQUIRE(tracker.link() == "two");
    REQUIRE(tracker.link_parameters() == "id=2");
}

TEST_CASE("Tracker ignores unrelated OSC payloads", "[tracker]") {
    REQUIRE_FALSE(text_test::track("\x1b]0;title\x07").link_open());
    REQUIRE_FALSE(text_test::track("\x1b]8;no-semicolon\x07").link_open());
    REQUIRE_FALSE(text_test::track("\x1b]8;;\x07").link_open());
}

TEST_CASE("Tracker resets on RIS", "[tracker]") {
    const auto tracker = text_test::track(
        "\x1b[1;31m\x1b]8;;https://example.test\x1b\\\x1b"
        "c");

    REQUIRE(tracker.style() == Style{});
    REQUIRE_FALSE(tracker.link_open());
}

TEST_CASE("Tracker ignores non-SGR CSI sequences", "[tracker]") {
    REQUIRE(text_test::track("\x1b[?25m").style() == Style{});
    REQUIRE(text_test::track("\x1b[1;2$m").style() == Style{});
}

TEST_CASE("Tracker reset clears style and link state", "[tracker]") {
    auto tracker =
        text_test::track("\x1b[1;31m\x1b]8;;https://example.test\x1b\\");

    REQUIRE(tracker.style() != Style{});
    REQUIRE(tracker.link_open());

    tracker.reset();

    REQUIRE(tracker.style() == Style{});
    REQUIRE_FALSE(tracker.link_open());
    REQUIRE(tracker.link().empty());
    REQUIRE(tracker.link_parameters().empty());
}

TEST_CASE("Tracker ends clean after generated styled text", "[tracker][fuzz]") {
    text_test::Rng rng{0xA11CE};

    for (int iteration = 0; iteration < 200; ++iteration) {
        const std::string text =
            text_test::random_styled(rng, rng.range(0, 80));

        REQUIRE(text_test::clean(text));
    }
}

TEST_CASE("Tracker ignores non-style events", "[tracker]") {
    Tracker tracker;

    tracker.apply(Print{"text"});
    tracker.apply(Execute{0x07});
    tracker.apply(Dcs{});
    tracker.apply(Ss3{'A'});

    REQUIRE(tracker.style() == Style{});
    REQUIRE_FALSE(tracker.link_open());
}

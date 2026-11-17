#include <catch2/catch_test_macros.hpp>
#include <string>

#include "ansi/ansi.hpp"

using namespace ansi;

static std::string render(auto fn) {
    StringSink sink;
    fn(sink);
    return sink.buf;
}

TEST_CASE("SGR reset") {
    Style s;

    REQUIRE(render([&](auto& out) { sgr(out, s); }) == "\x1b[0m");
}

TEST_CASE("SGR attributes") {
    struct Case {
        Attr attr;
        const char* on;
    };

    constexpr Case cases[] = {
        {Attr::Bold, "\x1b[0;1m"},    {Attr::Faint, "\x1b[0;2m"},
        {Attr::Italic, "\x1b[0;3m"},  {Attr::Blink, "\x1b[0;5m"},
        {Attr::Reverse, "\x1b[0;7m"}, {Attr::Conceal, "\x1b[0;8m"},
        {Attr::Strike, "\x1b[0;9m"}};

    for (const auto& c : cases) {
        Style s;
        s.attrs = c.attr;

        REQUIRE(render([&](auto& out) { sgr(out, s); }) == c.on);
    }
}

TEST_CASE("SGR underline styles") {
    struct Case {
        UnderlineStyle style;
        const char* expected;
    };

    constexpr Case cases[] = {{UnderlineStyle::None, "\x1b[0m"},
                              {UnderlineStyle::Single, "\x1b[0;4m"},
                              {UnderlineStyle::Double, "\x1b[0;4:2m"},
                              {UnderlineStyle::Curly, "\x1b[0;4:3m"},
                              {UnderlineStyle::Dotted, "\x1b[0;4:4m"},
                              {UnderlineStyle::Dashed, "\x1b[0;4:5m"}};

    for (const auto& c : cases) {
        Style s;
        s.underline = c.style;

        REQUIRE(render([&](auto& out) { sgr(out, s); }) == c.expected);
    }
}

TEST_CASE("SGR foreground colors") {
    struct Case {
        Color color;
        const char* expected;
    };

    const Case cases[] = {{Color{}, "\x1b[0m"},
                          {colors::red, "\x1b[0;31m"},
                          {colors::bright_blue, "\x1b[0;94m"},
                          {Color::indexed(200), "\x1b[0;38;5;200m"},
                          {Color::rgb(1, 2, 3), "\x1b[0;38;2;1;2;3m"}};

    for (const auto& c : cases) {
        Style s;
        s.fg = c.color;

        REQUIRE(render([&](auto& out) { sgr(out, s); }) == c.expected);
    }
}

TEST_CASE("SGR background colors") {
    struct Case {
        Color color;
        const char* expected;
    };

    const Case cases[] = {{Color{}, "\x1b[0m"},
                          {colors::green, "\x1b[0;42m"},
                          {colors::bright_red, "\x1b[0;101m"},
                          {Color::indexed(200), "\x1b[0;48;5;200m"},
                          {Color::rgb(1, 2, 3), "\x1b[0;48;2;1;2;3m"}};

    for (const auto& c : cases) {
        Style s;
        s.bg = c.color;

        REQUIRE(render([&](auto& out) { sgr(out, s); }) == c.expected);
    }
}

TEST_CASE("SGR underline colors") {
    struct Case {
        Color color;
        const char* expected;
    };

    const Case cases[] = {{Color{}, "\x1b[0m"},
                          {Color::indexed(200), "\x1b[0;58;5;200m"},
                          {Color::rgb(1, 2, 3), "\x1b[0;58;2;1;2;3m"}};

    for (const auto& c : cases) {
        Style s;
        s.underline_color = c.color;

        REQUIRE(render([&](auto& out) { sgr(out, s); }) == c.expected);
    }
}

TEST_CASE("SGR diff does nothing for equal styles") {
    Style s;
    s.attrs = Attr::Bold | Attr::Italic;
    s.fg = colors::red;

    REQUIRE(render([&](auto& out) { sgr_diff(out, s, s); }).empty());
}

TEST_CASE("SGR diff handles bold and faint") {
    Style bold;
    bold.attrs = Attr::Bold;

    Style faint;
    faint.attrs = Attr::Faint;

    Style both;
    both.attrs = Attr::Bold | Attr::Faint;

    REQUIRE(render([&](auto& out) { sgr_diff(out, bold, faint); }) ==
            "\x1b[22;2m");

    REQUIRE(render([&](auto& out) { sgr_diff(out, both, bold); }) ==
            "\x1b[22;1m");
}

TEST_CASE("SGR diff turns attributes off") {
    Style from;
    from.attrs = Attr::Bold | Attr::Italic | Attr::Strike | Attr::Reverse |
                 Attr::Blink | Attr::Conceal;

    Style to;

    REQUIRE(render([&](auto& out) { sgr_diff(out, from, to); }) == "\x1b[0m");
}

TEST_CASE("SGR diff handles colors") {
    Style from;
    from.fg = colors::red;
    from.bg = colors::blue;

    Style to;
    to.fg = Color::rgb(10, 20, 30);
    to.bg = Color::indexed(42);

    REQUIRE(render([&](auto& out) { sgr_diff(out, from, to); }) ==
            "\x1b[38;2;10;20;30;48;5;42m");
}

TEST_CASE("SGR diff handles underline changes") {
    Style from;
    from.underline = UnderlineStyle::Single;

    Style to;
    to.underline = UnderlineStyle::Curly;

    REQUIRE(render([&](auto& out) { sgr_diff(out, from, to); }) == "\x1b[4:3m");

    REQUIRE(render([&](auto& out) { sgr_diff(out, to, from); }) == "\x1b[4m");

    REQUIRE(render([&](auto& out) { sgr_diff(out, from, Style{}); }) ==
            "\x1b[24m");
}

TEST_CASE("SGR diff round trips") {
    std::vector<Style> styles;

    styles.emplace_back();

    for (Attr a :
         {Attr::Bold, Attr::Faint, Attr::Italic, Attr::Blink, Attr::Reverse,
          Attr::Conceal, Attr::Strike, Attr::Bold | Attr::Faint}) {
        Style s;
        s.attrs = a;
        styles.push_back(s);
    }

    for (UnderlineStyle u :
         {UnderlineStyle::Single, UnderlineStyle::Double, UnderlineStyle::Curly,
          UnderlineStyle::Dotted, UnderlineStyle::Dashed}) {
        Style s;
        s.underline = u;
        styles.push_back(s);
    }

    {
        Style s;
        s.fg = colors::red;
        s.bg = Color::indexed(200);
        s.underline_color = Color::rgb(1, 2, 3);
        styles.push_back(s);
    }
    {
        Style s;
        s.attrs = Attr::Bold | Attr::Faint | Attr::Italic;
        s.underline = UnderlineStyle::Curly;
        s.fg = Color::rgb(20, 30, 40);
        s.bg = colors::bright_blue;
        styles.push_back(s);
    }
    {
        Style s;
        s.attrs = Attr::Bold | Attr::Italic;
        s.fg = colors::red;
        styles.push_back(s);
    }
    {
        Style s;
        s.attrs = Attr::Faint | Attr::Reverse;
        s.bg = colors::blue;
        styles.push_back(s);
    }
    {
        Style s;
        s.underline = UnderlineStyle::Double;
        s.underline_color = colors::bright_green;
        styles.push_back(s);
    }
    {
        Style s;
        s.attrs = Attr::Bold | Attr::Faint | Attr::Strike;
        s.underline = UnderlineStyle::Dashed;
        s.fg = Color::indexed(200);
        styles.push_back(s);
    }

    for (const auto& from : styles) {
        for (const auto& to : styles) {
            const auto diff =
                render([&](auto& out) { sgr_diff(out, from, to); });

            if (from == to)
                REQUIRE(diff.empty());
            else
                REQUIRE(diff.starts_with("\x1b["));
        }
    }

    REQUIRE(styles.size() >= 20);
}
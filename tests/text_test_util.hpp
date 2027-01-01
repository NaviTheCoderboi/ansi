#ifndef ANSI_TESTS_TEXT_TEST_UTIL_HPP
#define ANSI_TESTS_TEXT_TEST_UTIL_HPP

#include <array>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <string>
#include <string_view>

#include "ansi/event.hpp"
#include "ansi/parser.hpp"
#include "ansi/sink.hpp"
#include "ansi/style.hpp"
#include "ansi/text_model.hpp"
#include "ansi/tracker.hpp"
#include "ansi/utf8.hpp"

namespace text_test {

inline constexpr std::array<ansi::TextModel, 2> models{
    ansi::TextModel::Grapheme, ansi::TextModel::Codepoint};

template <class Fn>
std::string render(Fn&& fn) {
    ansi::StringSink sink;
    fn(sink);
    return sink.buf;
}

inline std::string utf8(std::initializer_list<char32_t> code_points) {
    ansi::StringSink sink;

    for (const char32_t cp : code_points) (void)ansi::encode(cp, sink);

    return sink.buf;
}

inline ansi::Tracker track(std::string_view text) {
    ansi::Tracker tracker;
    auto handler = [&tracker](const ansi::Event& event) {
        tracker.apply(event);
    };

    ansi::Parser<decltype(handler)> parser{handler};
    parser.feed(text);

    return tracker;
}

inline bool clean(std::string_view text) {
    const ansi::Tracker tracker = track(text);
    return tracker.style() == ansi::Style{} && !tracker.link_open();
}

class Rng {
   public:
    explicit Rng(std::uint64_t seed) : state_(seed) {}

    std::uint32_t next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 7;
        state_ ^= state_ << 17;
        return static_cast<std::uint32_t>(state_ >> 32);
    }

    int range(int low, int high) {
        if (high <= low) return low;

        return low + static_cast<int>(
                         next() % static_cast<std::uint32_t>(high - low + 1));
    }

   private:
    std::uint64_t state_;
};

inline std::string random_styled(Rng& rng, int length) {
    static constexpr std::string_view styles[] = {
        "\x1b[31m",       "\x1b[42m",         "\x1b[1;4m",        "\x1b[4:3m",
        "\x1b[38;5;200m", "\x1b[38;2;1;2;3m", "\x1b[48;2;4;5;6m", "\x1b[0m",
        "\x1b[22;23;24m", "\x1b[7m",          "\x1b[9m",          "\x1b[39;49m",
    };

    std::string out;
    bool link_open = false;

    for (int i = 0; i < length; ++i) {
        if (rng.range(0, 4) == 0) {
            const auto style =
                styles[rng.range(0, static_cast<int>(std::size(styles)) - 1)];
            out += style;
        }

        if (rng.range(0, 20) == 0) {
            if (link_open) {
                out += "\x1b]8;;\x1b\\";
                link_open = false;
            } else {
                out += "\x1b]8;;https://example.test/";
                out += std::to_string(rng.range(0, 99));
                out += "\x1b\\";
                link_open = true;
            }
        }

        const int pick = rng.range(0, 9);
        out += pick == 0 ? ' ' : static_cast<char>('a' + rng.range(0, 25));
    }

    if (link_open) out += "\x1b]8;;\x1b\\";
    out += "\x1b[0m";

    return out;
}

}  // namespace text_test

#endif  // ANSI_TESTS_TEXT_TEST_UTIL_HPP

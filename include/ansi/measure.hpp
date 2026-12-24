#ifndef ANSI_MEASURE_HPP
#define ANSI_MEASURE_HPP

#include <string>
#include <string_view>
#include <variant>

#include "ansi/event.hpp"
#include "ansi/parser.hpp"
#include "ansi/width.hpp"

namespace ansi {

namespace detail {

struct MeasureHandler {
    std::string text;

    void operator()(const Event& event) {
        if (const auto* print = std::get_if<Print>(&event))
            text.append(print->text);
    }
};

}  // namespace detail

inline int width(std::string_view text) {
    detail::MeasureHandler handler;
    Parser<detail::MeasureHandler&> parser{handler};
    parser.feed(text);

    return string_width(handler.text);
}

inline int measure(std::string_view text) { return width(text); }

}  // namespace ansi

#endif  // ANSI_MEASURE_HPP

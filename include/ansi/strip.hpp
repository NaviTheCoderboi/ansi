#ifndef ANSI_STRIP_HPP
#define ANSI_STRIP_HPP

#include <string>
#include <string_view>
#include <variant>

#include "ansi/event.hpp"
#include "ansi/parser.hpp"
#include "ansi/sink.hpp"

namespace ansi {

namespace detail {

template <Sink S>
struct StripHandler {
    S& out;

    void operator()(const Event& event) const {
        if (const auto* print = std::get_if<Print>(&event)) {
            out.write(print->text);
            return;
        }

        if (const auto* execute = std::get_if<Execute>(&event)) {
            if (execute->c0 != '\n' && execute->c0 != '\t') return;

            const char c = static_cast<char>(execute->c0);
            out.write(std::string_view{&c, 1});
        }
    }
};

}  // namespace detail

template <Sink S>
void strip(S& out, std::string_view text) {
    detail::StripHandler<S> handler{out};
    Parser<detail::StripHandler<S>&> parser{handler};
    parser.feed(text);
}

inline std::string strip(std::string_view text) {
    StringSink sink;
    strip(sink, text);
    return sink.buf;
}

}  // namespace ansi

#endif  // ANSI_STRIP_HPP

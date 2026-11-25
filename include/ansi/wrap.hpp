#ifndef ANSI_WRAP_HPP
#define ANSI_WRAP_HPP

#include <string>
#include <string_view>
#include <variant>

#include "ansi/event.hpp"
#include "ansi/grapheme.hpp"
#include "ansi/parser.hpp"
#include "ansi/sgr.hpp"
#include "ansi/sink.hpp"
#include "ansi/tracker.hpp"
#include "ansi/width.hpp"

namespace ansi {

template <Sink S>
void wrap(S& out, std::string_view text, int width) {
    if (width < 1) width = 1;

    Tracker tracker;
    std::string pending;
    int column = 0;

    auto line_break = [&] {
        const bool styled = tracker.style() != Style{};

        if (styled) sgr(out, {});
        out.write("\n");
        if (styled) sgr(out, tracker.style());

        column = 0;
    };

    auto flush = [&] {
        const std::string_view run = pending;
        std::size_t offset = 0;

        while (offset < run.size()) {
            const std::size_t length = next_grapheme(run.substr(offset));
            if (length == 0) break;

            const auto cluster = run.substr(offset, length);
            const int cluster_width = grapheme_width(cluster);

            if (cluster_width > 0 && column > 0 &&
                column + cluster_width > width)
                line_break();

            out.write(cluster);
            column += cluster_width;
            offset += length;
        }

        pending.clear();
    };

    auto handler = [&](const Event& event) {
        if (const auto* print = std::get_if<Print>(&event)) {
            pending.append(print->text);
            return;
        }

        flush();

        if (const auto* execute = std::get_if<Execute>(&event)) {
            if (execute->c0 == '\n') {
                line_break();
            } else {
                const char c = static_cast<char>(execute->c0);
                out.write(std::string_view{&c, 1});
            }

            return;
        }

        tracker.apply(event);
        detail::emit_event(out, event);
    };

    Parser<decltype(handler)> parser{handler};
    parser.feed(text);

    flush();

    if (tracker.style() != Style{}) sgr(out, {});
    if (tracker.link_open()) detail::write_hyperlink_close(out);
}

}  // namespace ansi

#endif  // ANSI_WRAP_HPP

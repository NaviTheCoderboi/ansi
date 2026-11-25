#ifndef ANSI_TRUNCATE_HPP
#define ANSI_TRUNCATE_HPP

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>

#include "ansi/event.hpp"
#include "ansi/grapheme.hpp"
#include "ansi/measure.hpp"
#include "ansi/parser.hpp"
#include "ansi/sgr.hpp"
#include "ansi/sink.hpp"
#include "ansi/tracker.hpp"
#include "ansi/width.hpp"

namespace ansi {

template <Sink S>
void truncate(S& out, std::string_view text, int max_width,
              std::string_view tail = "") {
    if (max_width <= 0) return;

    const int total = width(text);
    const int tail_width = string_width(tail);
    const bool cut = total > max_width;
    const int content_budget =
        cut ? std::max(0, max_width - tail_width) : max_width;
    const bool tail_fits = tail_width <= max_width;

    Tracker tracker;
    std::string pending;
    int column = 0;
    bool stopped = false;

    auto flush = [&] {
        const std::string_view run = pending;
        std::size_t offset = 0;

        while (offset < run.size()) {
            const std::size_t length = next_grapheme(run.substr(offset));
            if (length == 0) break;

            const auto cluster = run.substr(offset, length);
            const int cluster_width = grapheme_width(cluster);

            if (column + cluster_width > content_budget) {
                stopped = true;
                break;
            }

            out.write(cluster);
            column += cluster_width;
            offset += length;
        }

        pending.clear();
    };

    auto handler = [&](const Event& event) {
        if (stopped) return;

        if (const auto* print = std::get_if<Print>(&event)) {
            pending.append(print->text);
            return;
        }

        flush();
        if (stopped) return;

        tracker.apply(event);
        detail::emit_event(out, event);
    };

    Parser<decltype(handler)> parser{handler};
    parser.feed(text);

    flush();

    if (stopped && tail_fits) out.write(tail);

    if (tracker.style() != Style{}) sgr(out, {});
    if (tracker.link_open()) detail::write_hyperlink_close(out);
}

}  // namespace ansi

#endif  // ANSI_TRUNCATE_HPP

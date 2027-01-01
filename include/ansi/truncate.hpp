#ifndef ANSI_TRUNCATE_HPP
#define ANSI_TRUNCATE_HPP

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>

#include "ansi/event.hpp"
#include "ansi/measure.hpp"
#include "ansi/parser.hpp"
#include "ansi/sgr.hpp"
#include "ansi/sink.hpp"
#include "ansi/text_model.hpp"
#include "ansi/tracker.hpp"

namespace ansi {

namespace detail {

template <Sink S>
void truncate_impl(S& out, std::string_view text, TextModel model,
                   int max_width, std::string_view tail) {
    if (max_width <= 0) return;

    const int total = width(model, text);
    const int tail_width = detail::text_width(model, tail);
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
            const Unit unit = next_unit(model, run.substr(offset));
            if (unit.bytes == 0) break;

            const auto cluster = run.substr(offset, unit.bytes);

            if (column + unit.width > content_budget) {
                stopped = true;
                break;
            }

            out.write(cluster);
            column += unit.width;
            offset += unit.bytes;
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

}  // namespace detail

template <Sink S>
void truncate(S& out, std::string_view text, TextModel model, int max_width,
              std::string_view tail = "") {
    detail::truncate_impl(out, text, model, max_width, tail);
}

template <Sink S>
void truncate(S& out, TextModel model, std::string_view text, int max_width,
              std::string_view tail = "") {
    detail::truncate_impl(out, text, model, max_width, tail);
}

template <Sink S>
void truncate(S& out, std::string_view text, int max_width, TextModel model,
              std::string_view tail = "") {
    detail::truncate_impl(out, text, model, max_width, tail);
}

template <Sink S>
void truncate(S& out, std::string_view text, int max_width,
              std::string_view tail, TextModel model = TextModel::Grapheme) {
    detail::truncate_impl(out, text, model, max_width, tail);
}

}  // namespace ansi

#endif  // ANSI_TRUNCATE_HPP

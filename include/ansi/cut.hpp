#ifndef ANSI_CUT_HPP
#define ANSI_CUT_HPP

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>

#include "ansi/event.hpp"
#include "ansi/parser.hpp"
#include "ansi/sgr.hpp"
#include "ansi/sink.hpp"
#include "ansi/text_model.hpp"
#include "ansi/tracker.hpp"

namespace ansi {

namespace detail {

template <Sink S>
void cut_impl(S& out, std::string_view text, TextModel model, int start_col,
              int end_col) {
    start_col = std::max(start_col, 0);

    if (end_col <= start_col) return;

    Tracker tracker;
    std::string pending;
    int column = 0;
    bool started = false;
    bool finished = false;

    auto emit_state = [&] {
        if (tracker.style() != Style{}) sgr(out, tracker.style());
        if (tracker.link_open())
            detail::write_hyperlink(out, tracker.link_parameters(),
                                    tracker.link());
    };

    auto flush = [&] {
        const std::string_view run = pending;
        std::size_t offset = 0;

        while (offset < run.size()) {
            if (column >= end_col) {
                finished = true;
                break;
            }

            const Unit unit = next_unit(model, run.substr(offset));
            if (unit.bytes == 0) break;

            const auto cluster = run.substr(offset, unit.bytes);
            const int cluster_width = unit.width;
            const int cluster_start = column;
            const int cluster_end = cluster_start + cluster_width;

            if (cluster_width == 0) {
                if (cluster_start >= start_col && cluster_start < end_col) {
                    if (!started) {
                        emit_state();
                        started = true;
                    }
                    out.write(cluster);
                }

                offset += unit.bytes;
                continue;
            }

            if (cluster_end <= start_col) {
                column = cluster_end;
                offset += unit.bytes;
                continue;
            }

            const int overlap_start = std::max(cluster_start, start_col);
            const int overlap_end = std::min(cluster_end, end_col);

            if (overlap_end > overlap_start) {
                if (!started) {
                    emit_state();
                    started = true;
                }

                if (cluster_start >= start_col && cluster_end <= end_col) {
                    out.write(cluster);
                } else {
                    for (int i = overlap_start; i < overlap_end; ++i)
                        out.write(" ");
                }
            }

            column = cluster_end;
            offset += unit.bytes;

            if (column >= end_col) {
                finished = true;
                break;
            }
        }

        pending.clear();
    };

    auto handler = [&](const Event& event) {
        if (finished) return;

        if (const auto* print = std::get_if<Print>(&event)) {
            pending.append(print->text);
            return;
        }

        flush();
        if (finished) return;

        const Style previous_style = tracker.style();
        const bool had_link = tracker.link_open();
        const std::string previous_uri = tracker.link_uri;
        const std::string previous_params = tracker.link_params;

        tracker.apply(event);

        if (!started) return;

        if (tracker.style() != previous_style) {
            if (tracker.style() != Style{})
                sgr(out, tracker.style());
            else
                sgr(out, {});
        }

        if (tracker.link_open() != had_link ||
            tracker.link_uri != previous_uri ||
            tracker.link_params != previous_params) {
            if (had_link &&
                (!tracker.link_open() || tracker.link_uri != previous_uri ||
                 tracker.link_params != previous_params))
                detail::write_hyperlink_close(out);

            if (tracker.link_open())
                detail::write_hyperlink(out, tracker.link_parameters(),
                                        tracker.link());
        }
    };

    Parser<decltype(handler)> parser{handler};
    parser.feed(text);

    flush();

    if (started) {
        if (tracker.style() != Style{}) sgr(out, {});
        if (tracker.link_open()) detail::write_hyperlink_close(out);
    }
}

}  // namespace detail

template <Sink S>
void cut(S& out, std::string_view text, TextModel model, int start_col,
         int end_col) {
    detail::cut_impl(out, text, model, start_col, end_col);
}

template <Sink S>
void cut(S& out, TextModel model, std::string_view text, int start_col,
         int end_col) {
    detail::cut_impl(out, text, model, start_col, end_col);
}

template <Sink S>
void cut(S& out, std::string_view text, int start_col, int end_col,
         TextModel model = TextModel::Grapheme) {
    detail::cut_impl(out, text, model, start_col, end_col);
}

}  // namespace ansi

#endif  // ANSI_CUT_HPP

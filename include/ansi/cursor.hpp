
#ifndef ANSI_CURSOR_HPP
#define ANSI_CURSOR_HPP

#include <cstdint>

#include "ansi/csi.hpp"

namespace ansi {

namespace detail {

template <Sink S>
void cursor_move(S& out, std::uint64_t n, char final) {
    if (n == 0) return;

    if (n == 1)
        fmt::csi(out, final);
    else
        fmt::csi(out, n, final);
}

}  // namespace detail

template <Sink S>
void cursor_up(S& out, std::uint64_t n = 1) {
    detail::cursor_move(out, n, 'A');
}

template <Sink S>
void cursor_down(S& out, std::uint64_t n = 1) {
    detail::cursor_move(out, n, 'B');
}

template <Sink S>
void cursor_forward(S& out, std::uint64_t n = 1) {
    detail::cursor_move(out, n, 'C');
}

template <Sink S>
void cursor_back(S& out, std::uint64_t n = 1) {
    detail::cursor_move(out, n, 'D');
}

template <Sink S>
void cursor_to(S& out, std::uint64_t row, std::uint64_t col) {
    fmt::csi(out, row + 1, col + 1, 'H');
}

template <Sink S>
void cursor_column(S& out, std::uint64_t col) {
    fmt::csi(out, col + 1, 'G');
}

template <Sink S>
void cursor_home(S& out) {
    fmt::csi(out, 'H');
}

}  // namespace ansi

#endif  // ANSI_CURSOR_HPP

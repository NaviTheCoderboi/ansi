
#ifndef ANSI_CURSOR_HPP
#define ANSI_CURSOR_HPP

#include <cstdint>

#include "ansi/csi.hpp"

namespace ansi {

enum class CursorShape : std::uint8_t {
    Default,
    Block,
    Underline,
    Bar,
};

namespace detail {

inline constexpr std::uint64_t cursor_shape_code(CursorShape shape) noexcept {
    switch (shape) {
        case CursorShape::Default:
            return 0;
        case CursorShape::Block:
            return 2;
        case CursorShape::Underline:
            return 4;
        case CursorShape::Bar:
            return 6;
    }

    return 0;
}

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

// DECSCUSR: CSI Ps SP q. 0 default, 2 steady block, 4 steady underline,
// 6 steady bar.
template <Sink S>
void cursor_shape(S& out, CursorShape shape) {
    out.write("\x1b[");
    fmt::write_uint(out, detail::cursor_shape_code(shape));
    out.write(" q");
}

}  // namespace ansi

#endif  // ANSI_CURSOR_HPP

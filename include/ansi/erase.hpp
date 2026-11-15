#ifndef ANSI_ERASE_HPP
#define ANSI_ERASE_HPP

#include <cstdint>

#include "ansi/csi.hpp"

namespace ansi {

enum class EraseMode : std::uint8_t { ToEnd = 0, ToStart = 1, All = 2 };

template <Sink S>
void erase_display(S& out, EraseMode mode = EraseMode::ToEnd) {
    const auto n = static_cast<std::uint8_t>(mode);

    fmt::csi(out, n, 'J');
}

template <Sink S>
void erase_line(S& out, EraseMode mode = EraseMode::ToEnd) {
    const auto n = static_cast<std::uint8_t>(mode);

    fmt::csi(out, n, 'K');
}

template <Sink S>
void erase_scrollback(S& out) {
    fmt::csi(out, 3, 'J');
}

};  // namespace ansi

#endif  // ANSI_ERASE_HPP
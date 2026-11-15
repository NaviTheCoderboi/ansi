#ifndef ANSI_CSI_HPP
#define ANSI_CSI_HPP

#include <charconv>
#include <cstdint>

#include "ansi/sink.hpp"

namespace ansi::fmt {

template <Sink S>
void write_uint(S& out, std::uint64_t value) {
    char buffer[32];

    auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value);

    if (ec == std::errc{})
        out.write({buffer, static_cast<std::size_t>(ptr - buffer)});
}

template <Sink S>
void csi(S& out, char final) {
    out.write("\x1b[");
    out.write({&final, 1});
}

template <Sink S>
void csi(S& out, std::uint64_t n, char final) {
    out.write("\x1b[");
    write_uint(out, n);
    out.write({&final, 1});
}

template <Sink S>
void csi(S& out, std::uint64_t a, std::uint64_t b, char final) {
    out.write("\x1b[");
    write_uint(out, a);
    out.write(";");
    write_uint(out, b);
    out.write({&final, 1});
}

}  // namespace ansi::fmt

#endif  // ANSI_CSI_HPP
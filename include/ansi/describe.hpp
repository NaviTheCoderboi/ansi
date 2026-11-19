#ifndef ANSI_DESCRIBE_HPP
#define ANSI_DESCRIBE_HPP

// Human-readable event formatting, mainly ill use it for demos and tests.

#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

#include "ansi/event.hpp"

namespace ansi {

inline void append_hex(std::string& out, unsigned char c) {
    static constexpr char digits[] = "0123456789ABCDEF";

    out += digits[c >> 4];
    out += digits[c & 15];
}

inline void append_escaped(std::string& out, std::string_view s) {
    for (const unsigned char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += static_cast<char>(c);
        } else if (c < 0x20 || c == 0x7F) {
            out += "\\x";
            append_hex(out, c);
        } else {
            out += static_cast<char>(c);
        }
    }
}

inline std::string describe(const Event& ev) {
    return std::visit(
        [](const auto& e) -> std::string {
            using T = std::decay_t<decltype(e)>;

            std::string s;

            if constexpr (std::is_same_v<T, Print>) {
                s = "TEXT \"";
                append_escaped(s, e.text);
                s += '"';
            } else if constexpr (std::is_same_v<T, Execute>) {
                s = "C0 0x";
                append_hex(s, e.c0);
            } else if constexpr (std::is_same_v<T, Csi>) {
                s = "CSI ";
                if (e.private_marker) s += e.private_marker;

                for (std::size_t i = 0; i < e.params.size(); ++i) {
                    if (i) s += e.params.colon_before(i) ? ':' : ';';

                    s += std::to_string(e.params.values[i]);
                }

                s += e.intermediates.view();
                s += e.final;
            } else if constexpr (std::is_same_v<T, Esc>) {
                s = "ESC ";
                s += e.intermediates.view();
                s += e.final;
            } else if constexpr (std::is_same_v<T, Osc>) {
                s = "OSC \"";
                append_escaped(s, e.payload);
                s += '"';
            } else if constexpr (std::is_same_v<T, Dcs>) {
                s = "DCS ";
                if (e.private_marker) s += e.private_marker;

                for (std::size_t i = 0; i < e.params.size(); ++i) {
                    if (i) s += e.params.colon_before(i) ? ':' : ';';

                    s += std::to_string(e.params.values[i]);
                }

                s += e.intermediates.view();
                s += e.final;
                s += " \"";
                append_escaped(s, e.payload);
                s += '"';
            } else if constexpr (std::is_same_v<T, Ss3>) {
                s = "SS3 ";
                s += e.final;
            }

            return s;
        },
        ev);
}

}  // namespace ansi

#endif  // ANSI_DESCRIBE_HPP
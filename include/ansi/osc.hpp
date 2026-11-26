#ifndef ANSI_OSC_HPP
#define ANSI_OSC_HPP

#include <cstdint>
#include <string_view>

#include "ansi/base64.hpp"
#include "ansi/sink.hpp"

namespace ansi {

enum class OscTerminator : std::uint8_t {
    St,
    Bel,
};

namespace detail {

template <Sink S>
void write_osc_terminator(S& out, OscTerminator terminator) {
    if (terminator == OscTerminator::Bel)
        out.write("\x07");
    else
        out.write("\x1b\\");
}

template <Sink S>
void write_sanitized_osc_text(S& out, std::string_view text) {
    for (const char c : text) {
        const auto b = static_cast<unsigned char>(c);

        if (b < 0x20 || b == 0x7F)
            out.write(" ");
        else
            out.write(std::string_view{&c, 1});
    }
}

inline bool osc_field_has_control(std::string_view text) noexcept {
    for (const char c : text) {
        const auto b = static_cast<unsigned char>(c);

        if (b < 0x20 || b == 0x7F) return true;
    }

    return false;
}

inline bool valid_clipboard_selection(char selection) noexcept {
    return selection == 'c' || selection == 'p' || selection == 's' ||
           selection == 'q' || (selection >= '0' && selection <= '7');
}

template <Sink S>
void write_osc_prefix(S& out, std::string_view selector) {
    out.write("\x1b]");
    out.write(selector);
    out.write(";");
}

}  // namespace detail

template <Sink S>
void set_title(S& out, std::string_view title,
               OscTerminator terminator = OscTerminator::St) {
    detail::write_osc_prefix(out, "2");
    detail::write_sanitized_osc_text(out, title);
    detail::write_osc_terminator(out, terminator);
}

template <Sink S>
void set_icon_name(S& out, std::string_view name,
                   OscTerminator terminator = OscTerminator::St) {
    detail::write_osc_prefix(out, "1");
    detail::write_sanitized_osc_text(out, name);
    detail::write_osc_terminator(out, terminator);
}

template <Sink S>
void set_title_and_icon(S& out, std::string_view text,
                        OscTerminator terminator = OscTerminator::St) {
    detail::write_osc_prefix(out, "0");
    detail::write_sanitized_osc_text(out, text);
    detail::write_osc_terminator(out, terminator);
}

template <Sink S>
bool hyperlink(S& out, std::string_view uri, std::string_view params = {},
               OscTerminator terminator = OscTerminator::St) {
    if (uri.empty()) return false;
    if (detail::osc_field_has_control(uri)) return false;
    if (detail::osc_field_has_control(params)) return false;
    if (params.find(';') != std::string_view::npos) return false;

    out.write("\x1b]8;");
    out.write(params);
    out.write(";");
    out.write(uri);
    detail::write_osc_terminator(out, terminator);

    return true;
}

template <Sink S>
void hyperlink_close(S& out, OscTerminator terminator = OscTerminator::St) {
    out.write("\x1b]8;;");
    detail::write_osc_terminator(out, terminator);
}

template <Sink S>
bool clipboard_copy(S& out, std::string_view text, char selection = 'c',
                    OscTerminator terminator = OscTerminator::St) {
    if (!detail::valid_clipboard_selection(selection)) return false;

    out.write("\x1b]52;");
    const char selector[1] = {selection};
    out.write(std::string_view{selector, 1});
    out.write(";");
    base64_encode(out, text);
    detail::write_osc_terminator(out, terminator);

    return true;
}

template <Sink S>
bool clipboard_query(S& out, char selection = 'c',
                     OscTerminator terminator = OscTerminator::St) {
    if (!detail::valid_clipboard_selection(selection)) return false;

    out.write("\x1b]52;");
    const char selector[1] = {selection};
    out.write(std::string_view{selector, 1});
    out.write(";?");
    detail::write_osc_terminator(out, terminator);

    return true;
}

}  // namespace ansi

#endif  // ANSI_OSC_HPP

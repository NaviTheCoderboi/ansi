#ifndef ANSI_TRACKER_HPP
#define ANSI_TRACKER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

#include "ansi/event.hpp"
#include "ansi/sink.hpp"
#include "ansi/style.hpp"

namespace ansi {

namespace detail {

template <Sink S>
void write_hyperlink(S& out, std::string_view params, std::string_view uri) {
    out.write("\x1b]8;");
    out.write(params);
    out.write(";");
    out.write(uri);
    out.write("\x1b\\");
}

template <Sink S>
void write_hyperlink_close(S& out) {
    out.write("\x1b]8;;\x1b\\");
}

inline std::size_t sgr_group_end(const CsiParams& params,
                                 std::size_t start) noexcept {
    std::size_t end = start + 1;

    while (end < params.size() && params.colon_before(end)) ++end;

    return end;
}

inline std::uint8_t clamp_byte(std::uint32_t value) noexcept {
    return static_cast<std::uint8_t>(std::min<std::uint32_t>(value, 255));
}

template <Sink S>
void emit_event(S& out, const Event& event) {
    std::visit(
        [&out](const auto& value) {
            using T = std::decay_t<decltype(value)>;

            if constexpr (std::is_same_v<T, Print>) {
                out.write(value.text);
            } else if constexpr (std::is_same_v<T, Execute>) {
                const char c = static_cast<char>(value.c0);
                out.write(std::string_view{&c, 1});
            } else if constexpr (std::is_same_v<T, Csi>) {
                out.write("\x1b[");
                if (value.private_marker != 0)
                    out.write(std::string_view{&value.private_marker, 1});

                for (std::size_t i = 0; i < value.params.size(); ++i) {
                    if (i != 0)
                        out.write(value.params.colon_before(i) ? ":" : ";");

                    const std::string text =
                        std::to_string(value.params.values[i]);
                    out.write(text);
                }

                out.write(value.intermediates.view());
                out.write(std::string_view{&value.final, 1});
            } else if constexpr (std::is_same_v<T, Esc>) {
                out.write("\x1b");
                out.write(value.intermediates.view());
                out.write(std::string_view{&value.final, 1});
            } else if constexpr (std::is_same_v<T, Osc>) {
                out.write("\x1b]");
                out.write(value.payload);
                out.write("\x1b\\");
            } else if constexpr (std::is_same_v<T, Dcs>) {
                out.write("\x1bP");
                if (value.private_marker != 0)
                    out.write(std::string_view{&value.private_marker, 1});

                for (std::size_t i = 0; i < value.params.size(); ++i) {
                    if (i != 0)
                        out.write(value.params.colon_before(i) ? ":" : ";");

                    const std::string text =
                        std::to_string(value.params.values[i]);
                    out.write(text);
                }

                out.write(value.intermediates.view());
                out.write(std::string_view{&value.final, 1});
                out.write(value.payload);
                out.write("\x1b\\");
            } else if constexpr (std::is_same_v<T, Ss3>) {
                out.write("\x1bO");
                out.write(std::string_view{&value.final, 1});
            }
        },
        event);
}

}  // namespace detail

struct Tracker {
    Style current{};
    std::string link_params;
    std::string link_uri;

    [[nodiscard]] const Style& style() const noexcept { return current; }

    [[nodiscard]] bool link_open() const noexcept { return !link_uri.empty(); }

    [[nodiscard]] std::string_view link() const noexcept { return link_uri; }

    [[nodiscard]] std::string_view link_parameters() const noexcept {
        return link_params;
    }

    void reset() noexcept {
        current = {};
        link_params.clear();
        link_uri.clear();
    }

    void apply(const Event& event) {
        std::visit([this](const auto& value) { apply(value); }, event);
    }

    void apply(const Print&) noexcept {}

    void apply(const Execute&) noexcept {}

    void apply(const Dcs&) noexcept {}

    void apply(const Ss3&) noexcept {}

    void apply(const Esc& event) {
        if (event.intermediates.count == 0 && event.final == 'c') reset();
    }

    void apply(const Csi& event) {
        if (event.final != 'm') return;
        if (event.private_marker != 0) return;
        if (!event.intermediates.view().empty()) return;

        const auto& params = event.params;

        if (params.empty()) {
            current = {};
            return;
        }

        for (std::size_t i = 0; i < params.size();) {
            const std::size_t end = detail::sgr_group_end(params, i);
            const std::uint32_t code = params[i];

            if (code == 38 || code == 48 || code == 58) {
                Color color;
                bool have_color = false;
                std::size_t next = end;

                if (end > i + 1)
                    have_color = parse_colon_color(params, i, end, color);
                else
                    have_color = parse_semicolon_color(params, i, next, color);

                if (have_color) set_color(code, color);

                i = next;
                continue;
            }

            apply_code(params, i, end);
            i = end;
        }
    }

    void apply(const Osc& event) {
        const auto payload = event.payload;

        if (payload.size() < 2 || payload[0] != '8' || payload[1] != ';')
            return;

        const auto rest = payload.substr(2);
        const auto separator = rest.find(';');

        if (separator == std::string_view::npos) return;

        const auto params = rest.substr(0, separator);
        const auto uri = rest.substr(separator + 1);

        if (uri.empty()) {
            link_params.clear();
            link_uri.clear();
            return;
        }

        link_params.assign(params);
        link_uri.assign(uri);
    }

   private:
    static bool parse_colon_color(const CsiParams& params, std::size_t start,
                                  std::size_t end, Color& out) {
        const std::size_t count = end - start - 1;
        if (count < 1) return false;

        const std::uint32_t mode = params[start + 1];

        if (mode == 5 && count >= 2) {
            out = Color::indexed(detail::clamp_byte(params[start + 2]));
            return true;
        }

        if (mode == 2 && count >= 4) {
            out = Color::rgb(detail::clamp_byte(params[end - 3]),
                             detail::clamp_byte(params[end - 2]),
                             detail::clamp_byte(params[end - 1]));
            return true;
        }

        return false;
    }

    static bool parse_semicolon_color(const CsiParams& params,
                                      std::size_t start, std::size_t& next,
                                      Color& out) {
        const std::size_t mode_index = start + 1;
        if (mode_index >= params.size()) return false;

        const std::uint32_t mode = params[mode_index];
        next = mode_index + 1;

        if (mode == 5) {
            if (next >= params.size()) return false;

            out = Color::indexed(detail::clamp_byte(params[next]));
            ++next;
            return true;
        }

        if (mode == 2) {
            if (params.size() - next < 3) return false;

            out = Color::rgb(detail::clamp_byte(params[next]),
                             detail::clamp_byte(params[next + 1]),
                             detail::clamp_byte(params[next + 2]));
            next += 3;
            return true;
        }

        return false;
    }

    void set_color(std::uint32_t code, Color color) noexcept {
        switch (code) {
            case 38:
                current.fg = color;
                break;
            case 48:
                current.bg = color;
                break;
            case 58:
                current.underline_color = color;
                break;
            default:
                break;
        }
    }

    void apply_code(const CsiParams& params, std::size_t start,
                    std::size_t end) noexcept {
        const std::uint32_t code = params[start];

        switch (code) {
            case 0:
                current = {};
                break;
            case 1:
                current.attrs |= Attr::Bold;
                break;
            case 2:
                current.attrs |= Attr::Faint;
                break;
            case 3:
                current.attrs |= Attr::Italic;
                break;
            case 4:
                if (end > start + 1) {
                    switch (params[start + 1]) {
                        case 0:
                            current.underline = UnderlineStyle::None;
                            break;
                        case 1:
                            current.underline = UnderlineStyle::Single;
                            break;
                        case 2:
                            current.underline = UnderlineStyle::Double;
                            break;
                        case 3:
                            current.underline = UnderlineStyle::Curly;
                            break;
                        case 4:
                            current.underline = UnderlineStyle::Dotted;
                            break;
                        case 5:
                            current.underline = UnderlineStyle::Dashed;
                            break;
                        default:
                            break;
                    }
                } else {
                    current.underline = UnderlineStyle::Single;
                }
                break;
            case 5:
                current.attrs |= Attr::Blink;
                break;
            case 7:
                current.attrs |= Attr::Reverse;
                break;
            case 8:
                current.attrs |= Attr::Conceal;
                break;
            case 9:
                current.attrs |= Attr::Strike;
                break;
            case 21:
                current.underline = UnderlineStyle::Double;
                break;
            case 22:
                current.attrs &= ~(Attr::Bold | Attr::Faint);
                break;
            case 23:
                current.attrs &= ~Attr::Italic;
                break;
            case 24:
                current.underline = UnderlineStyle::None;
                break;
            case 25:
                current.attrs &= ~Attr::Blink;
                break;
            case 27:
                current.attrs &= ~Attr::Reverse;
                break;
            case 28:
                current.attrs &= ~Attr::Conceal;
                break;
            case 29:
                current.attrs &= ~Attr::Strike;
                break;
            case 39:
                current.fg = Color{};
                break;
            case 49:
                current.bg = Color{};
                break;
            case 59:
                current.underline_color = Color{};
                break;
            default:
                if (code >= 30 && code <= 37)
                    current.fg =
                        Color::basic_color(static_cast<BasicColor>(code - 30));
                else if (code >= 40 && code <= 47)
                    current.bg =
                        Color::basic_color(static_cast<BasicColor>(code - 40));
                else if (code >= 90 && code <= 97)
                    current.fg = Color::basic_color(
                        static_cast<BasicColor>(code - 90 + 8));
                else if (code >= 100 && code <= 107)
                    current.bg = Color::basic_color(
                        static_cast<BasicColor>(code - 100 + 8));
                break;
        }
    }
};

}  // namespace ansi

#endif  // ANSI_TRACKER_HPP

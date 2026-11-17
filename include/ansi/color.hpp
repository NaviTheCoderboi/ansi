#ifndef ANSI_COLOR_HPP
#define ANSI_COLOR_HPP

#include <cstdint>

namespace ansi {

enum class BasicColor : std::uint8_t {
    Black,
    Red,
    Green,
    Yellow,
    Blue,
    Magenta,
    Cyan,
    White,
    BrightBlack,
    BrightRed,
    BrightGreen,
    BrightYellow,
    BrightBlue,
    BrightMagenta,
    BrightCyan,
    BrightWhite
};

struct Color {
    enum class Kind : std::uint8_t { Default, Indexed, Rgb };

    Kind kind = Kind::Default;
    std::uint8_t index = 0;
    std::uint8_t r = 0, g = 0, b = 0;
    bool basic = false;

    static constexpr Color default_color() noexcept { return {}; }

    static constexpr Color indexed(std::uint8_t n) noexcept {
        return {Kind::Indexed, n, 0, 0, 0, false};
    }

    static constexpr Color basic_color(BasicColor c) noexcept {
        return {Kind::Indexed, static_cast<std::uint8_t>(c), 0, 0, 0, true};
    }

    static constexpr Color rgb(std::uint8_t r, std::uint8_t g,
                               std::uint8_t b) noexcept {
        return {Kind::Rgb, 0, r, g, b, false};
    }

    friend constexpr bool operator==(Color a, Color b) noexcept {
        if (a.kind != b.kind) return false;

        switch (a.kind) {
            case Kind::Default:
                return true;
            case Kind::Indexed:
                return a.index == b.index;
            case Kind::Rgb:
                return a.r == b.r && a.g == b.g && a.b == b.b;
        }

        return false;
    }
};

namespace colors {
inline constexpr Color black = Color::basic_color(BasicColor::Black);
inline constexpr Color red = Color::basic_color(BasicColor::Red);
inline constexpr Color green = Color::basic_color(BasicColor::Green);
inline constexpr Color yellow = Color::basic_color(BasicColor::Yellow);
inline constexpr Color blue = Color::basic_color(BasicColor::Blue);
inline constexpr Color magenta = Color::basic_color(BasicColor::Magenta);
inline constexpr Color cyan = Color::basic_color(BasicColor::Cyan);
inline constexpr Color white = Color::basic_color(BasicColor::White);

inline constexpr Color bright_black =
    Color::basic_color(BasicColor::BrightBlack);
inline constexpr Color bright_red = Color::basic_color(BasicColor::BrightRed);
inline constexpr Color bright_green =
    Color::basic_color(BasicColor::BrightGreen);
inline constexpr Color bright_yellow =
    Color::basic_color(BasicColor::BrightYellow);
inline constexpr Color bright_blue = Color::basic_color(BasicColor::BrightBlue);
inline constexpr Color bright_magenta =
    Color::basic_color(BasicColor::BrightMagenta);
inline constexpr Color bright_cyan = Color::basic_color(BasicColor::BrightCyan);
inline constexpr Color bright_white =
    Color::basic_color(BasicColor::BrightWhite);
}  // namespace colors

}  // namespace ansi

#endif  // ANSI_COLOR_HPP
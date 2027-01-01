#ifndef ANSI_COLOR_CONVERT_HPP
#define ANSI_COLOR_CONVERT_HPP

#include <array>
#include <cstdint>

#include "ansi/color.hpp"
#include "ansi/color_depth.hpp"
#include "ansi/style.hpp"

namespace ansi {

/*
Color downsampling for terminals with less than truecolor. These functions are
pure: no state, no I/O, no environment access.

Decisions:
  * Buffers and Pool paints are truecolor-only: drawing and interning keep
    the authored colors at full depth, and there is no reduced-depth buffer.
    Conversion happens only at emission time, when a paint is emitted or
    changed by the diff.
  * Distance is plain squared RGB Euclidean distance: simple, predictable, and
    matching the xterm palette exactly. A perceptual metric can replace it
    later if output looks wrong.
  * Ties pick the lowest palette index. In particular, an RGB->16 tie picks
    the lower BasicColor, and an RGB->256 tie between the 6x6x6 cube and gray
    ramp picks the cube because its indices (16..231) are lower than gray
    (232..255).
  * The 16-color palette uses the standard xterm RGB values. Those are only
    defaults: terminals theme the 16 colors, so Basic16 results depend on the
    user's theme.
  * At Indexed256, RGB never maps into indices 0..15. Those are reserved for
    the user's themed colors and would rarely match what the application
    meant, so RGB chooses only among the 240 cube/gray entries 16..255.
  * SGR 58 underline color exists only as indexed or RGB. Below Indexed256 it
    is dropped to Default rather than converted.
  * ColorDepth::None removes every foreground/background/underline color but
    keeps attributes and underline style (NO_COLOR behavior).
*/

namespace detail {

struct Rgb8 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};

// Standard xterm default 16-color palette.
inline constexpr std::array<Rgb8, 16> kXtermPalette16 = {{
    {0, 0, 0},        // 0 black
    {205, 0, 0},      // 1 red
    {0, 205, 0},      // 2 green
    {205, 205, 0},    // 3 yellow
    {0, 0, 238},      // 4 blue
    {205, 0, 205},    // 5 magenta
    {0, 205, 205},    // 6 cyan
    {229, 229, 229},  // 7 white
    {127, 127, 127},  // 8 bright black
    {255, 0, 0},      // 9 bright red
    {0, 255, 0},      // 10 bright green
    {255, 255, 0},    // 11 bright yellow
    {92, 92, 255},    // 12 bright blue
    {255, 0, 255},    // 13 bright magenta
    {0, 255, 255},    // 14 bright cyan
    {255, 255, 255},  // 15 bright white
}};

inline constexpr std::array<int, 6> kCubeLevels = {0, 95, 135, 175, 215, 255};

inline constexpr int sq_dist(int r1, int g1, int b1, int r2, int g2,
                             int b2) noexcept {
    const int dr = r1 - r2;
    const int dg = g1 - g2;
    const int db = b1 - b2;

    return dr * dr + dg * dg + db * db;
}

inline constexpr int abs_int(int value) noexcept {
    return value < 0 ? -value : value;
}

inline constexpr Rgb8 indexed_to_rgb(std::uint8_t index) noexcept {
    if (index < 16) return kXtermPalette16[index];

    if (index < 232) {
        const int i = static_cast<int>(index) - 16;

        return Rgb8{
            static_cast<std::uint8_t>(
                kCubeLevels[static_cast<std::size_t>(i / 36)]),
            static_cast<std::uint8_t>(
                kCubeLevels[static_cast<std::size_t>((i / 6) % 6)]),
            static_cast<std::uint8_t>(
                kCubeLevels[static_cast<std::size_t>(i % 6)]),
        };
    }

    const auto level =
        static_cast<std::uint8_t>(8 + 10 * (static_cast<int>(index) - 232));

    return Rgb8{level, level, level};
}

inline constexpr std::uint8_t nearest_palette16(int r, int g, int b) noexcept {
    int best = 0;
    int best_distance = sq_dist(r, g, b, kXtermPalette16[0].r,
                                kXtermPalette16[0].g, kXtermPalette16[0].b);

    for (int i = 1; i < 16; ++i) {
        const int distance =
            sq_dist(r, g, b, kXtermPalette16[static_cast<std::size_t>(i)].r,
                    kXtermPalette16[static_cast<std::size_t>(i)].g,
                    kXtermPalette16[static_cast<std::size_t>(i)].b);

        if (distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }

    return static_cast<std::uint8_t>(best);
}

// Nearest cube channel level. Midpoints between adjacent levels are 47.5,
// 115, 155, 195 and 235; ties stay on the lower level so the lower cube index
// wins. The 0/95 midpoint is fractional, so <= 47 selects level 0.
inline constexpr int nearest_cube_channel(int value) noexcept {
    if (value <= 47) return 0;
    if (value <= 115) return 1;
    if (value <= 155) return 2;
    if (value <= 195) return 3;
    if (value <= 235) return 4;

    return 5;
}

inline constexpr std::uint8_t rgb_to_256(int r, int g, int b) noexcept {
    const int cr_i = nearest_cube_channel(r);
    const int cg_i = nearest_cube_channel(g);
    const int cb_i = nearest_cube_channel(b);

    const int cr = kCubeLevels[static_cast<std::size_t>(cr_i)];
    const int cg = kCubeLevels[static_cast<std::size_t>(cg_i)];
    const int cb = kCubeLevels[static_cast<std::size_t>(cb_i)];

    const int cube_index = 16 + 36 * cr_i + 6 * cg_i + cb_i;
    const int cube_distance = sq_dist(r, g, b, cr, cg, cb);

    // Gray candidate 8 + 10*i minimizes squared distance at the i nearest to
    // the channel average. Comparing |3*level - (r+g+b)| avoids floating
    // point and keeps ties on the lower gray index.
    const int sum = r + g + b;
    int gray_i = 0;
    int gray_difference = abs_int(24 - sum);

    for (int i = 1; i < 24; ++i) {
        const int difference = abs_int(24 + 30 * i - sum);

        if (difference < gray_difference) {
            gray_i = i;
            gray_difference = difference;
        }
    }

    const int gray_level = 8 + 10 * gray_i;
    const int gray_index = 232 + gray_i;
    const int gray_distance =
        sq_dist(r, g, b, gray_level, gray_level, gray_level);

    // Cube indices are always lower than gray-ramp indices, so a distance tie
    // keeps the cube candidate.
    if (gray_distance < cube_distance)
        return static_cast<std::uint8_t>(gray_index);

    return static_cast<std::uint8_t>(cube_index);
}

}  // namespace detail

inline constexpr Color downsample(Color color, ColorDepth depth) noexcept {
    switch (depth) {
        case ColorDepth::TrueColor:
            return color;

        case ColorDepth::None:
            return Color{};

        case ColorDepth::Indexed256:
            if (color.kind == Color::Kind::Rgb) {
                return Color::indexed(
                    detail::rgb_to_256(color.r, color.g, color.b));
            }

            // Default, basic-16 and indexed colors pass through.
            return color;

        case ColorDepth::Basic16:
            if (color.kind == Color::Kind::Default) return color;

            if (color.kind == Color::Kind::Rgb) {
                const auto index =
                    detail::nearest_palette16(color.r, color.g, color.b);
                return Color::basic_color(static_cast<BasicColor>(index));
            }

            // Indexed 0-15 pass through; 16-255 become their xterm RGB value
            // first and then the nearest basic color.
            if (color.index < 16) return color;

            {
                const detail::Rgb8 rgb = detail::indexed_to_rgb(color.index);
                const auto index =
                    detail::nearest_palette16(rgb.r, rgb.g, rgb.b);
                return Color::basic_color(static_cast<BasicColor>(index));
            }
    }

    return color;
}

inline constexpr Style downsample(const Style& style,
                                  ColorDepth depth) noexcept {
    Style out = style;

    out.fg = downsample(style.fg, depth);
    out.bg = downsample(style.bg, depth);

    if (depth == ColorDepth::Basic16 || depth == ColorDepth::None)
        out.underline_color = Color{};
    else
        out.underline_color = downsample(style.underline_color, depth);

    return out;
}

}  // namespace ansi

#endif  // ANSI_COLOR_CONVERT_HPP

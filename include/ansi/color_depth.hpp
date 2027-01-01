#ifndef ANSI_COLOR_DEPTH_HPP
#define ANSI_COLOR_DEPTH_HPP

#include <string_view>

namespace ansi {

// How many colors the renderer may emit. Buffers always store truecolor;
// downsample() converts only at emission time.
enum class ColorDepth {
    None,
    Basic16,
    Indexed256,
    TrueColor,
};

/*
Detects the color depth solely from environment values. The function is pure
so it can be tested without touching the process environment; Terminal reads
COLORTERM, TERM and NO_COLOR with getenv() and passes them in.

`no_color` is true only when NO_COLOR is present and non-empty.
Rules, in order:
  * NO_COLOR non-empty -> None
  * COLORTERM == "truecolor" or "24bit" -> TrueColor
  * TERM contains "256color" -> Indexed256
  * TERM empty or "dumb" -> None
  * anything else -> Basic16

Detection is environment-only: there is no terminal query or probe for color
depth.
*/
inline constexpr ColorDepth detect_color_depth(std::string_view colorterm,
                                               std::string_view term,
                                               bool no_color) noexcept {
    if (no_color) return ColorDepth::None;

    if (colorterm == "truecolor" || colorterm == "24bit")
        return ColorDepth::TrueColor;

    if (term.find("256color") != std::string_view::npos)
        return ColorDepth::Indexed256;

    if (term.empty() || term == "dumb") return ColorDepth::None;

    return ColorDepth::Basic16;
}

}  // namespace ansi

#endif  // ANSI_COLOR_DEPTH_HPP

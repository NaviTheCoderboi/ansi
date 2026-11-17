#include <catch2/catch_test_macros.hpp>
#include <type_traits>

#include "ansi/color.hpp"

using namespace ansi;

TEST_CASE("Color values") {
    STATIC_REQUIRE(std::is_trivially_copyable_v<Color>);

    REQUIRE(Color{} == Color::default_color());
    REQUIRE(Color::indexed(42) == Color::indexed(42));
    REQUIRE(Color::indexed(42) != Color::indexed(43));

    REQUIRE(Color::rgb(1, 2, 3) == Color::rgb(1, 2, 3));
    REQUIRE(Color::rgb(1, 2, 3) != Color::rgb(1, 2, 4));

    REQUIRE(colors::red == Color::indexed(1));
    REQUIRE(colors::bright_white == Color::indexed(15));
}
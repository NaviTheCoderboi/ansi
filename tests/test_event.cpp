#include <catch2/catch_test_macros.hpp>
#include <type_traits>
#include <variant>

#include "ansi/event.hpp"

using namespace ansi;

TEST_CASE("CSI parameters expose their values", "[event]") {
    const CsiParams params{
        .values = {7, 0},
        .count = 2,
        .colon_mask = 1U << 1,
    };

    REQUIRE_FALSE(params.empty());
    REQUIRE(params.size() == 2);
    REQUIRE(params[0] == 7);
    REQUIRE(params[1] == 0);
    REQUIRE(params[2] == 0);
    REQUIRE(params.get(0, 99) == 7);
    REQUIRE(params.get(1, 99) == 99);
    REQUIRE(params.get(2, 99) == 99);
    REQUIRE_FALSE(params.colon_before(0));
    REQUIRE(params.colon_before(1));
    REQUIRE_FALSE(params.colon_before(kMaxParams));
}

TEST_CASE("Empty CSI parameters use fallbacks", "[event]") {
    const CsiParams params{};

    REQUIRE(params.empty());
    REQUIRE(params.size() == 0);
    REQUIRE(params[0] == 0);
    REQUIRE(params.get(0, 42) == 42);
}

TEST_CASE("CSI parameter equality compares active data", "[event]") {
    const CsiParams first{
        .values = {1, 2},
        .count = 2,
        .colon_mask = 1U << 1,
    };
    const CsiParams same{
        .values = {1, 2},
        .count = 2,
        .colon_mask = 1U << 1,
    };
    const CsiParams different_value{
        .values = {1, 3},
        .count = 2,
        .colon_mask = 1U << 1,
    };
    const CsiParams different_separator{
        .values = {1, 2},
        .count = 2,
    };

    REQUIRE(first == same);
    REQUIRE_FALSE(first == different_value);
    REQUIRE_FALSE(first == different_separator);
}

TEST_CASE("Intermediate bytes expose a view", "[event]") {
    const Intermediates intermediates{
        .bytes = {'(', ')'},
        .count = 2,
    };
    const Intermediates same{
        .bytes = {'(', ')'},
        .count = 2,
    };
    const Intermediates different{
        .bytes = {'(', '('},
        .count = 2,
    };

    REQUIRE(intermediates.view() == "()");
    REQUIRE(intermediates == same);
    REQUIRE_FALSE(intermediates == different);
}

TEST_CASE("Event payload types support equality", "[event]") {
    REQUIRE(Print{"text"} == Print{"text"});
    REQUIRE_FALSE(Print{"text"} == Print{"other"});

    REQUIRE(Execute{0x07} == Execute{0x07});
    REQUIRE_FALSE(Execute{0x07} == Execute{0x08});

    REQUIRE(Csi{} == Csi{});
    REQUIRE_FALSE((Csi{.params = {},
                       .intermediates = {},
                       .private_marker = 0,
                       .final = 'm'} == Csi{.params = {},
                                            .intermediates = {},
                                            .private_marker = 0,
                                            .final = 'H'}));

    REQUIRE(Esc{} == Esc{});
    REQUIRE_FALSE((Esc{.intermediates = {}, .final = '7'} ==
                   Esc{.intermediates = {}, .final = '8'}));

    REQUIRE(Osc{"payload"} == Osc{"payload"});
    REQUIRE_FALSE(Osc{"payload"} == Osc{"other"});

    REQUIRE(Dcs{} == Dcs{});
    REQUIRE_FALSE((Dcs{.params = {},
                       .intermediates = {},
                       .private_marker = 0,
                       .final = '|',
                       .payload = {}} == Dcs{.params = {},
                                             .intermediates = {},
                                             .private_marker = 0,
                                             .final = 'q',
                                             .payload = {}}));
    REQUIRE(Ss3{'A'} == Ss3{'A'});
    REQUIRE_FALSE(Ss3{'A'} == Ss3{'B'});
}

TEST_CASE("Event is a variant of all payload types", "[event]") {
    STATIC_REQUIRE(std::variant_size_v<Event> == 7);

    const Event event = Csi{
        .params = {}, .intermediates = {}, .private_marker = 0, .final = 'm'};

    REQUIRE(std::holds_alternative<Csi>(event));
    REQUIRE(std::get<Csi>(event).final == 'm');
    REQUIRE(std::holds_alternative<Print>(Event{}));
}

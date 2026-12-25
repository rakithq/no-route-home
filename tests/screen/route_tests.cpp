// The route in directions that the first mission does not have.
#include "rakit_test.hpp"
#include "screen/route.hpp"
#include "sim/mission.hpp"

#include <string>
#include <vector>

using namespace no_route_home::screen;

namespace {

constexpr no_route_home::sim::Crossing middle{.column = 10, .row = 10};

// One line for each leg.
std::string text_of(const std::vector<Leg>& route) {
    std::string text;
    for (const Leg& leg : route) {
        text += leg.place + " | " + leg.red + "\n";
    }
    return text;
}

} // namespace

TEST_CASE("the route goes left and down, and becomes red from the other side") {
    // 4 columns and 2 rows: 330 units. The red part has 165 of them: the last leg with 45,
    // and half of the 240 units before it.
    CHECK(text_of(make_route(middle, {.column = 6, .row = 12}, 5000)) ==
          "--column: 10; --row: 10; --columns: 0; --rows: 1 | "
          "left: 0; bottom: 0; width: 100%; height: 0.000%\n"
          "--column: 6; --row: 11; --columns: 4; --rows: 0 | "
          "top: 0; left: 0; width: 50.000%; height: 100%\n"
          "--column: 6; --row: 11; --columns: 0; --rows: 1 | "
          "left: 0; bottom: 0; width: 100%; height: 100.000%\n");
}

TEST_CASE("the route on one street has only one leg") {
    CHECK(text_of(make_route(middle, {.column = 13, .row = 10}, 2500)) ==
          "--column: 10; --row: 10; --columns: 3; --rows: 0 | "
          "top: 0; right: 0; width: 25.000%; height: 100%\n");
}

TEST_CASE("the route to the next street has no leg without a length") {
    // The middle between two rows next to each other is one of them.
    CHECK(make_route(middle, {.column = 12, .row = 11}, 0).size() == 2);
    CHECK(make_route(middle, {.column = 10, .row = 9}, 0).size() == 1);
    CHECK(make_route(middle, middle, 0).empty());
}

// The line on the city from the player to the connected computer.
#pragma once

#include "sim/mission.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace no_route_home::screen {

// A straight part of the route, along one street. Both texts are for a `style` attribute.
struct Leg {
    // The columns and rows of the city, as variables for the style sheet.
    std::string place;
    // The red part in it.
    std::string red;
};

// The legs from the player to the target. The red part starts at the target. It has the same
// share of the full length as `way` has of `sim::full_way`.
[[nodiscard]] std::vector<Leg> make_route(sim::Crossing player, sim::Crossing target,
                                          std::uint32_t way);

// The place of one end of the route, for a `style` attribute.
[[nodiscard]] std::string place_of(sim::Crossing crossing);

} // namespace no_route_home::screen

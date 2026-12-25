#include "screen/route.hpp"

#include "sim/mission.hpp"
#include "sim/simulation.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <ranges>
#include <string>
#include <vector>

namespace no_route_home::screen {

namespace {

// The size of the grid of the streets in scripts/draw-city.py. The style sheet has the same
// numbers as a part of the city.
constexpr int column_width = 60;
constexpr int row_height = 45;

int length_of(sim::Crossing one, sim::Crossing other) {
    return (std::abs(one.column - other.column) * column_width) +
           (std::abs(one.row - other.row) * row_height);
}

// The leg between two corners. The red part starts at `start`, and has this part of the leg,
// from 0 to 1.
Leg make_leg(sim::Crossing start, sim::Crossing end, double red_part) {
    constexpr double all = 100.0;
    const int columns = std::abs(start.column - end.column);
    const int rows = std::abs(start.row - end.row);
    const std::string red =
        columns > 0 ? std::format("top: 0; {}: 0; width: {:.3f}%; height: 100%",
                                  start.column < end.column ? "left" : "right", all * red_part)
                    : std::format("left: 0; {}: 0; width: 100%; height: {:.3f}%",
                                  start.row < end.row ? "top" : "bottom", all * red_part);
    return {
        .place = std::format("--column: {}; --row: {}; --columns: {}; --rows: {}",
                             std::min(start.column, end.column), std::min(start.row, end.row),
                             columns, rows),
        .red = red,
    };
}

} // namespace

std::vector<Leg> make_route(sim::Crossing player, sim::Crossing target, std::uint32_t way) {
    // Half of the rows, then all columns, then the other rows.
    const int middle = (player.row + target.row) / 2;
    const std::array corners{
        player,
        sim::Crossing{.column = player.column, .row = middle},
        sim::Crossing{.column = target.column, .row = middle},
        target,
    };
    double red = static_cast<double>(length_of(player, target)) * way / sim::full_way;
    std::vector<Leg> legs;
    // From the target to the player, as the red part grows.
    for (const auto& [start, end] : corners | std::views::reverse | std::views::pairwise) {
        const double length = length_of(start, end);
        if (length > 0.0) {
            const double red_here = std::min(red, length);
            red -= red_here;
            legs.push_back(make_leg(start, end, red_here / length));
        }
    }
    // The UI draws the last one on top, and red has to be on top at each corner.
    std::ranges::reverse(legs);
    return legs;
}

std::string place_of(sim::Crossing crossing) {
    return std::format("--column: {}; --row: {}", crossing.column, crossing.row);
}

} // namespace no_route_home::screen

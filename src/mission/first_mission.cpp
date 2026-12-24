#include "mission/first_mission.hpp"

#include "sim/mission.hpp"

namespace no_route_home::mission {

sim::Mission first_mission() {
    sim::Mission mission;
    mission.laptop.name = "laptop";
    mission.laptop.user = "kite";
    mission.laptop.home.folders = {
        {.name = "loot", .folders = {}, .files = {}},
        {.name = "music", .folders = {}, .files = {}},
    };
    mission.laptop.home.files = {"notes.txt"};
    return mission;
}

} // namespace no_route_home::mission

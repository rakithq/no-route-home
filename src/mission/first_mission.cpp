#include "mission/first_mission.hpp"

#include "sim/mission.hpp"

namespace no_route_home::mission {

namespace {

constexpr const char* notes = "Things to do\n"
                              "- pay the rent before Friday\n"
                              "- buy a new battery for the laptop\n"
                              "- give the red umbrella back to Ines\n"
                              "\n"
                              "The workshop\n"
                              "- front door: the bell does not work, so knock\n"
                              "- back door: the key is under the third brick\n"
                              "- the light is on the left side\n"
                              "- close the door, because the cat runs away\n"
                              "\n"
                              "Never write a password in a file. Also not in this one.\n";

sim::Computer laptop() {
    const sim::Folder music{
        .name = "music",
        .folders = {},
        .files =
            {
                {.name = "night-bus.mp3", .content = sim::Kilobytes{4210}},
                {.name = "rain-on-tin.mp3", .content = sim::Kilobytes{3875}},
                {.name = "old-demo.mp3", .content = sim::Kilobytes{1960}},
                {
                    .name = "songs.txt",
                    .content = "Night Bus - 4:29\nRain on Tin - 4:07\nOld Demo - 2:05\n",
                },
            },
    };
    const sim::Folder home{
        .name = "kite",
        .folders = {{.name = "loot", .folders = {}, .files = {}}, music},
        .files = {{.name = "notes.txt", .content = notes}},
    };
    const sim::Folder system{
        .name = "system",
        .folders = {},
        .files = {{.name = "version.txt", .content = "Crow OS 2.6\n"}},
    };
    return {
        .name = "laptop",
        .address = "198.51.100.7",
        .root =
            {
                .name = "",
                .folders = {{.name = "home", .folders = {home}, .files = {}}, system},
                .files = {},
            },
        .users =
            {
                {
                    .name = "kite",
                    .home = "/home/kite",
                    .can_read = {"/"},
                    .can_write = {"/home/kite"},
                },
            },
    };
}

} // namespace

sim::Mission first_mission() {
    return {.laptop = laptop()};
}

} // namespace no_route_home::mission

#include "mission/first_mission.hpp"

#include "sim/mission.hpp"

#include <chrono>
#include <vector>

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

// Two places on the city, with no panel of the screen in front of them.
constexpr sim::Crossing place_of_laptop{.column = 17, .row = 16};
constexpr sim::Crossing place_of_practice{.column = 22, .row = 10};

constexpr sim::TraceNumbers trace_of_practice{
    .start_delay = std::chrono::seconds{45},
    .length = std::chrono::seconds{60},
};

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
        .services = {},
        .crossing = place_of_laptop,
    };
}

constexpr const char* readme = "This computer is for practice.\n"
                               "\n"
                               "Everybody can read this folder. Port 2210 has a login:\n"
                               "user robin, password \"paper boat\"\n";

// A computer to try the commands. All services in it are invented.
sim::Computer practice() {
    const sim::Folder pub{
        .name = "pub",
        .folders = {},
        .files =
            {
                {.name = "readme.txt", .content = readme},
                {.name = "tide-table.dat", .content = sim::Kilobytes{450}},
            },
    };
    const sim::Folder robin{
        .name = "robin",
        .folders = {},
        .files = {{.name = "ideas.txt", .content = "A map of all bus stops at night\n"}},
    };
    const std::vector<sim::Service> services{
        {.port = 21, .name = "ferry", .version = "2.1", .access = sim::Access::weak},
        {.port = 80, .name = "leaflet", .version = "1.0", .access = sim::Access::open},
        {.port = 2210, .name = "bolt", .version = "4.2", .access = sim::Access::login},
    };
    return {
        .name = "practice",
        .address = "192.0.2.10",
        .root =
            {
                .name = "",
                .folders =
                    {
                        {.name = "home", .folders = {robin}, .files = {}},
                        {.name = "log", .folders = {}, .files = {}},
                        pub,
                    },
                .files = {},
            },
        .users =
            {
                {
                    .name = "guest",
                    .home = "/pub",
                    .can_read = {"/pub", "/log"},
                    .can_write = {},
                },
                {
                    .name = "robin",
                    .home = "/home/robin",
                    .can_read = {"/"},
                    .can_write = {"/home/robin", "/log"},
                    .password = "paper boat",
                },
            },
        .services = services,
        .log_folder = "/log",
        .trace = trace_of_practice,
        .crossing = place_of_practice,
    };
}

} // namespace

sim::Mission first_mission() {
    using namespace std::chrono_literals;
    // A Thursday.
    constexpr std::chrono::local_days day{std::chrono::year{2005} / std::chrono::March / 3};
    constexpr std::chrono::local_seconds start = day + 23h + 40min;
    constexpr sim::Work work{.scan = 800, .connect = 200};
    return {
        .laptop = laptop(),
        .others = {practice()},
        .start = start,
        .work = work,
    };
}

} // namespace no_route_home::mission

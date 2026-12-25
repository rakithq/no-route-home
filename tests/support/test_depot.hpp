// The small game with two more computers: the depot, and a shed with no ports.
#pragma once

#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"
#include "test_game.hpp"

#include <chrono>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::test {

// The laptop has the address 192.0.2.1. On the depot, guest can read /pub and the
// logs, and mia can also delete the logs.
[[nodiscard]] inline Mission mission_with_depot() {
    Mission mission = small_mission();
    mission.laptop.root.folders[0].folders[0].folders.push_back(
        {.name = "loot", .folders = {}, .files = {}});
    const Folder pub{
        .name = "pub",
        .folders = {{.name = "old", .folders = {}, .files = {}}},
        .files =
            {
                {.name = "list.txt", .content = "nails\nrope\n"},
                {.name = "photo.dat", .content = Kilobytes{250}},
            },
    };
    const Folder mia{
        .name = "mia",
        .folders = {},
        .files = {{.name = "letter.txt", .content = "hello\n"}},
    };
    mission.others.push_back({
        .name = "depot",
        .address = "192.0.2.20",
        .root =
            {
                .name = "",
                .folders =
                    {
                        pub,
                        {.name = "home", .folders = {mia}, .files = {}},
                        {.name = "log", .folders = {}, .files = {}},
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
                    .name = "mia",
                    .home = "/home/mia",
                    .can_read = {"/"},
                    .can_write = {"/home/mia", "/log"},
                    .password = "tin roof",
                },
            },
        .services =
            {
                {.port = 80, .name = "leaflet", .version = "1.0", .access = sim::Access::open},
                {.port = 21, .name = "ferry", .version = "2.1", .access = sim::Access::weak},
                {.port = 2210, .name = "bolt", .version = "4", .access = sim::Access::login},
            },
        .log_folder = "/log",
        .trace = {.start_delay = std::chrono::seconds{45}, .length = std::chrono::seconds{60}},
        .crossing = {.column = 21, .row = 7},
    });
    mission.others.push_back({
        .name = "shed",
        .address = "192.0.2.30",
        .root = {.name = "", .folders = {}, .files = {}},
        .users = {},
        .services = {},
    });
    // 3 March 2005, 23:40.
    mission.start = std::chrono::local_days{std::chrono::year{2005} / 3 / 3} +
                    std::chrono::hours{23} + std::chrono::minutes{40};
    return mission;
}

[[nodiscard]] inline Simulation start_with_depot() {
    return start(mission_with_depot());
}

// The job is to get photo.dat from the depot, with no log and no connection at the end.
[[nodiscard]] inline Mission mission_with_job() {
    Mission mission = mission_with_depot();
    mission.job = sim::Job{
        .title = sim::Key{"test.title"},
        .text = sim::Key{"test.text"},
        .goals =
            {
                {.text = sim::Key{"test.photo"}, .condition = sim::FileInLoot{"photo.dat"}},
                {.text = sim::Key{"test.no_log"}, .condition = sim::NoLogLeft{"192.0.2.20"}},
                {.text = sim::Key{"test.disconnect"}, .condition = sim::NoConnection{}},
            },
    };
    return mission;
}

[[nodiscard]] inline Simulation start_with_job() {
    return start(mission_with_job());
}

// The output of a slow command after this time, without the line itself.
[[nodiscard]] inline std::string slow_answer(Simulation& game, std::string_view line,
                                             std::chrono::milliseconds time) {
    game.run(line);
    game.advance(time);
    const std::vector<Line> lines = game.read().new_lines;
    return lines.empty() ? "no line" : show(std::span(lines).subspan(1));
}

// The output of a scan of the depot.
inline constexpr std::string_view depot_ports = "d[PORT   SERVICE   VERSION   ]d[WAY IN]/"
                                                "n[80     leaflet   1.0       ]n[open]/"
                                                "n[21     ferry     2.1       ]w[weak guest]/"
                                                "n[2210   bolt      4         ]d[login]/";

} // namespace no_route_home::test

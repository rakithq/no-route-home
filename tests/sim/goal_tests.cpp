// The goals of a job, and the two ends of a mission.
#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"
#include "test_depot.hpp"
#include "test_game.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using namespace no_route_home::sim;
using namespace no_route_home::test;
using namespace std::chrono_literals;

namespace {

constexpr std::string_view as_mia = "connect 192.0.2.20 2210 -u mia -p \"tin roof\"";

// One sign for each goal: x when it is done.
std::string goals_of(Simulation& game) {
    std::string signs;
    for (const GoalReading& goal : game.read().job.goals) {
        signs += goal.done ? 'x' : '-';
    }
    return signs;
}

// The end as text, for example "complete 14 s, no trace" or "found by noise, 2 more, leave".
std::string ending_of(Simulation& game) {
    const std::optional<Ending> ending = game.read().ending;
    if (!ending) {
        return "no end";
    }
    if (const auto* const complete = std::get_if<Complete>(&*ending)) {
        return std::format("complete {}, {}", complete->time_used,
                           complete->trace_started ? "trace" : "no trace");
    }
    const auto& found = std::get<Found>(*ending);
    return std::format("found by {}, {} more, {}",
                       found.cause == TraceCause::time ? "time" : "noise", found.more_noise,
                       found.open_goal);
}

// The job of the depot with only its first goal: get the photo.
Mission mission_with_one_goal() {
    Mission mission = mission_with_job();
    if (mission.job) {
        mission.job->goals.erase(mission.job->goals.begin() + 1, mission.job->goals.end());
    }
    return mission;
}

void run(Simulation& game, std::string_view line, std::chrono::milliseconds time = 0ms) {
    game.run(line);
    game.advance(time);
}

} // namespace

TEST_CASE("a new game first tells the player to type help") {
    Simulation game(mission_with_job(),
                    Texts("start.help = For help, type\n", [](std::string_view) {}));
    CHECK(show(game.read().new_lines) == "d[For help, type ]c[help]/");
    CHECK(show(game.read().new_lines).empty());
}

TEST_CASE("the reading has the texts of the job, with the addresses of the computers") {
    Simulation game = start_with_job();
    const JobReading job = game.read().job;
    CHECK(job.title == "A photo");
    CHECK(job.text == "192.0.2.1 needs the photo of 192.0.2.20");
    REQUIRE(job.goals.size() == 3);
    CHECK(job.goals[0].text == "get the photo");
    CHECK(job.goals[1].text == "leave no log on 192.0.2.20");
    CHECK(job.goals[2].text == "leave");
}

TEST_CASE("a goal is done only when all goals before it are done") {
    Simulation game = start_with_job();
    // There is no log and no connection, but the file is missing.
    CHECK(goals_of(game) == "---");
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 2490ms);
    CHECK(goals_of(game) == "---");
    game.advance(10ms);
    CHECK(goals_of(game) == "x--");
    run(game, "rm /log/0303-234002.log");
    CHECK(goals_of(game) == "xx-");
    CHECK(ending_of(game) == "no end");
    run(game, "disconnect");
    CHECK(goals_of(game) == "xxx");
    CHECK(ending_of(game) == "complete 4s, no trace");
}

TEST_CASE("a goal loses its mark when it is not true any more") {
    Simulation game = start_with_job();
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    run(game, "disconnect");
    CHECK(goals_of(game) == "x--");
    run(game, "rm loot/photo.dat");
    CHECK(goals_of(game) == "---");
}

TEST_CASE("a second visit writes a second log, and both have to go") {
    Simulation game = start_with_job();
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    run(game, "disconnect");
    run(game, as_mia, 2s);
    static_cast<void>(game.read());
    CHECK(answer(game, "ls /log") == "n[0303-234002.log   0303-234007.log]/");
    run(game, "rm /log/0303-234007.log");
    CHECK(goals_of(game) == "x--");
    run(game, "rm /log/0303-234002.log");
    CHECK(goals_of(game) == "xx-");
    run(game, "disconnect");
    CHECK(ending_of(game) == "complete 7s, no trace");
}

TEST_CASE("only a log with the address of the laptop counts") {
    Mission mission = mission_with_job();
    std::vector<Folder>& folders = mission.others[0].root.folders;
    const auto log = std::ranges::find(folders, "log", &Folder::name);
    // Each of these has the text of the address in it, but is a different address.
    log->files = {
        {.name = "1.log", .content = "from 192.0.2.10"},
        {.name = "2.log", .content = "from 9192.0.2.1"},
        {.name = "3.log", .content = "from 5.192.0.2.1"},
        {.name = "4.log", .content = "from 192.0.2.1.5"},
        {.name = "5.log", .content = Kilobytes{8}},
    };
    Simulation game = start(mission);
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    CHECK(goals_of(game) == "x--");
    run(game, "rm /log/0303-234002.log");
    CHECK(goals_of(game) == "xx-");

    // The full address, after a different one and before the end of a sentence.
    log->files.push_back({.name = "6.log", .content = "192.0.2.10 and 192.0.2.1. Two\n"});
    game = start(mission);
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    run(game, "rm /log/0303-234002.log");
    CHECK(goals_of(game) == "x--");
}

TEST_CASE("a log on a different computer does not count") {
    Mission mission = mission_with_job();
    Computer second = mission.others[0];
    second.name = "second";
    second.address = "192.0.2.21";
    mission.others.push_back(second);
    Simulation game = start(std::move(mission));
    run(game, "connect 192.0.2.21 80", 2s);
    run(game, "get photo.dat", 3s);
    CHECK(goals_of(game) == "xx-");
    run(game, "disconnect");
    CHECK(ending_of(game) == "complete 5s, no trace");
}

TEST_CASE("a mission can also be complete at the end of a copy in the background") {
    Simulation game = start(mission_with_one_goal());
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat &", 2490ms);
    CHECK(ending_of(game) == "no end");
    game.advance(10ms);
    CHECK(ending_of(game).starts_with("complete"));
}

TEST_CASE("a mission can also be complete at the end of a copy, and wait stops there") {
    Simulation game = start(mission_with_one_goal());
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat &");
    run(game, "scan 192.0.2.30 &");
    run(game, "wait 60");
    CHECK(ending_of(game) == "complete 7s, no trace");
}

TEST_CASE("the end of a mission tells if a trace started, also one that is stopped") {
    Simulation game = start_with_job();
    run(game, "connect 192.0.2.20 21 -u guest", 2s);
    run(game, "get photo.dat", 3s);
    run(game, "disconnect");
    run(game, as_mia, 2s);
    run(game, "rm /log/0303-234002.log");
    run(game, "rm /log/0303-234007.log");
    run(game, "disconnect");
    CHECK(ending_of(game) == "complete 7s, trace");
}

TEST_CASE("the time used is the one of the game, with each wait") {
    Simulation game = start_with_job();
    run(game, "wait 3600", 990ms);
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    run(game, "rm /log/0304-004002.log");
    run(game, "disconnect");
    CHECK(ending_of(game) == "complete 3605s, no trace");
}

TEST_CASE("after a complete mission, no command runs and the time stands still") {
    Simulation game = start_with_job();
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    run(game, "rm /log/0303-234002.log");
    run(game, "scan 192.0.2.30 &");
    run(game, "disconnect");
    const auto end = game.read().now;
    run(game, "rm loot/photo.dat", 1min);
    run(game, "wait 5");
    const Reading reading = game.read();
    CHECK(reading.new_lines.empty());
    CHECK(reading.now == end);
    CHECK(goals_of(game) == "xxx");
    CHECK(ending_of(game) == "complete 5s, no trace");
}

TEST_CASE("after the trace found the player, no command runs and the time stands still") {
    Simulation game = start_with_job();
    run(game, "connect 192.0.2.20 80", 2s + 105s);
    const Reading found = game.read();
    CHECK(found.trace.state == TraceState::found);
    run(game, "connect 192.0.2.20 80", 1min);
    const Reading reading = game.read();
    CHECK(reading.new_lines.empty());
    CHECK(reading.now == found.now);
    CHECK(ending_of(game) == "found by time, 0 more, get the photo");
}

TEST_CASE("the end tells the first goal that was not done, and the goals keep their marks") {
    Simulation game = start_with_job();
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    CHECK(goals_of(game) == "x--");
    game.advance(2min);
    CHECK(ending_of(game) == "found by time, 0 more, leave no log on 192.0.2.20");
    CHECK(goals_of(game) == "x--");
}

TEST_CASE("the closed connection of the trace does not complete the mission") {
    Simulation game = start_with_job();
    run(game, as_mia, 2s);
    run(game, "get /pub/photo.dat", 3s);
    run(game, "rm /log/0303-234002.log");
    game.advance(2min);
    CHECK(goals_of(game) == "xx-");
    CHECK(ending_of(game) == "found by time, 0 more, leave");
}

TEST_CASE("the end tells what started the trace, and how many commands made it faster") {
    Simulation game = start_with_job();
    run(game, "connect 192.0.2.20 21 -u guest", 2s);
    run(game, "scan 192.0.2.20 &", 1s);
    run(game, "scan 192.0.2.20 &", 1min);
    CHECK(ending_of(game) == "found by noise, 2 more, get the photo");

    game = start_with_job();
    run(game, "connect 192.0.2.20 80", 2s + 45s);
    run(game, "scan 192.0.2.20 &", 1min);
    CHECK(ending_of(game) == "found by time, 1 more, get the photo");
}

// The task counts, and then the trace finds the player.
TEST_CASE(
    "a copy that ends in the same step as the trace counts as a goal, but the mission is lost") {
    Simulation game = start(mission_with_one_goal());
    run(game, "connect 192.0.2.20 21 -u guest", 2s);
    game.advance(57500ms);
    run(game, "get photo.dat", 2500ms);
    CHECK(goals_of(game) == "x");
    CHECK(ending_of(game) == "found by noise, 0 more, ");
}

TEST_CASE("without a job, only the trace ends the mission") {
    Simulation game = start_with_depot();
    run(game, "connect 192.0.2.20 80", 2s);
    run(game, "disconnect");
    CHECK(ending_of(game) == "no end");
    CHECK(game.read().job.goals.empty());
    run(game, "connect 192.0.2.20 80", 2s + 105s);
    CHECK(ending_of(game) == "found by time, 0 more, ");
}

TEST_CASE("the example with an address in the help uses the first computer of the mission") {
    Simulation game = start_with_job();
    CHECK(answer(game, "help scan | grep Such") == "d[Such as ]c[scan 192.0.2.20]/");
    CHECK(answer(game, "help connect | grep Such") == "d[Such as ]c[connect 192.0.2.20 80]/");
}

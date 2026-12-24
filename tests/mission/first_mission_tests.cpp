#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "test_texts.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace no_route_home;

TEST_CASE("the first mission starts on the laptop, and ls shows its files") {
    std::vector<std::string> problems;
    sim::Simulation game(mission::first_mission(), test::real_texts(problems));
    game.run("ls");
    const sim::Reading reading = game.read();
    REQUIRE(reading.prompt.size() == 1);
    CHECK(reading.prompt.front().text == "kite@laptop:~$ ");
    REQUIRE(reading.new_lines.size() == 2);
    CHECK(reading.new_lines[1].front().text == "loot/   music/   notes.txt");
    CHECK(problems.empty());
}

// RFC 5737 reserves these ranges for documentation, so no real computer has one
// of these addresses.
TEST_CASE("the address of the laptop is never the address of a real computer") {
    constexpr std::array<std::string_view, 3> reserved{"192.0.2.", "198.51.100.", "203.0.113."};
    const std::string address = mission::first_mission().laptop.address;
    CHECK(std::ranges::any_of(reserved, [&address](std::string_view range) {
        return address.starts_with(range) && address.size() > range.size();
    }));
}

TEST_CASE("the example of each command in the help works at the start of the first mission") {
    std::vector<std::string> problems;
    sim::Simulation list(mission::first_mission(), test::real_texts(problems));
    list.run("help");
    const std::vector<sim::Line> commands = list.read().new_lines;
    REQUIRE(commands.size() > 2);
    // Without the typed line and the last line, which is not about one command.
    for (const sim::Line& row : std::span(commands).subspan(1, commands.size() - 2)) {
        const std::string& padded = row.front().text;
        const std::string command = padded.substr(0, padded.find(' '));
        sim::Simulation game(mission::first_mission(), test::real_texts(problems));
        game.run("help " + command);
        const std::vector<sim::Line> help = game.read().new_lines;
        REQUIRE(help.size() == 5);
        const std::string example = help.back().back().text;
        CHECK(example.contains(command));
        game.run(example);
        const sim::Reading reading = game.read();
        for (const sim::Line& line : reading.new_lines) {
            CHECK(line.front().style != sim::Style::warning);
        }
        // These three have no output.
        const bool silent = command == "cd" || command == "rm" || command == "clear";
        CHECK((reading.new_lines.size() < 2) == silent);
    }
    CHECK(problems.empty());
}

TEST_CASE("the player can read all files of the laptop, and can delete only their own") {
    std::vector<std::string> problems;
    sim::Simulation game(mission::first_mission(), test::real_texts(problems));
    game.run("cat /system/version.txt");
    game.run("rm /system/version.txt");
    game.run("cat /system/version.txt");
    const std::vector<sim::Line> lines = game.read().new_lines;
    REQUIRE(lines.size() == 6);
    CHECK(lines[1].front().style == sim::Style::normal);
    CHECK(lines[3].front().style == sim::Style::warning);
    CHECK(lines[5] == lines[1]);
    CHECK(problems.empty());
}

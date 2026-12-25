#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "test_texts.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace no_route_home;

namespace {

// More time than a command of the examples needs.
constexpr std::chrono::seconds slow{10};

bool is_warning(const sim::Line& line) {
    return line.front().style == sim::Style::warning;
}

// Two of the commands work only during a connection, and one needs two tasks.
void prepare_for(std::string_view command, sim::Simulation& game) {
    if (command == "first") {
        game.run("scan 192.0.2.10 &");
        game.run("scan 192.0.2.10 &");
        CHECK(game.read().new_lines.size() == 4);
    }
    if (command == "get" || command == "disconnect") {
        game.run("connect 192.0.2.10 80");
        game.advance(slow);
        CHECK(game.read().prompt.front().text.contains("@practice:"));
    }
}

} // namespace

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
TEST_CASE("the address of a computer is never the address of a real one") {
    constexpr std::array<std::string_view, 3> reserved{"192.0.2.", "198.51.100.", "203.0.113."};
    const sim::Mission mission = mission::first_mission();
    std::vector<std::string> addresses{mission.laptop.address};
    for (const sim::Computer& computer : mission.others) {
        addresses.push_back(computer.address);
    }
    for (const std::string& address : addresses) {
        CHECK(std::ranges::any_of(reserved, [&address](std::string_view range) {
            return address.starts_with(range) && address.size() > range.size();
        }));
        CHECK(std::ranges::count(addresses, address) == 1);
    }
}

TEST_CASE("the player can enter each port of the practice computer with what they find there") {
    for (const std::string_view login : {
             "80",
             "21 -u guest",
             "2210 -u robin -p \"paper boat\"",
         }) {
        std::vector<std::string> problems;
        sim::Simulation game(mission::first_mission(), test::real_texts(problems));
        game.run("connect 192.0.2.10 " + std::string(login));
        game.advance(std::chrono::seconds{2});
        CHECK(game.read().prompt.front().text.contains("@practice:~$ "));
        game.run("cat /pub/readme.txt | grep robin");
        CHECK(game.read().new_lines.size() == 2);
        CHECK(problems.empty());
    }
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
        prepare_for(command, game);
        game.run("help " + command);
        const std::vector<sim::Line> help = game.read().new_lines;
        // One more line for a noisy command.
        const bool noisy = command == "scan" || command == "connect";
        REQUIRE(help.size() == (noisy ? 6 : 5));
        const std::string example = help.back().back().text;
        CHECK(example.contains(command));
        game.run(example);
        game.advance(slow);
        const sim::Reading reading = game.read();
        CHECK(std::ranges::none_of(reading.new_lines, is_warning));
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

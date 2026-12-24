#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "test_texts.hpp"

#include <string>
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

#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/simulation.hpp"
#include "test_game.hpp"

#include <chrono>
#include <utility>

using namespace no_route_home::sim;
using namespace no_route_home::test;
using namespace std::chrono_literals;

namespace {

constexpr std::chrono::local_seconds evening =
    std::chrono::local_days{std::chrono::year{2005} / 3 / 3} + 23h + 40min;

Simulation start_in_the_evening() {
    Mission mission = small_mission();
    mission.start = evening;
    return start(std::move(mission));
}

} // namespace

TEST_CASE("the clock starts at the time of the mission and moves with the real time") {
    Simulation game = start_in_the_evening();
    CHECK(game.read().now == evening);
    game.advance(999ms);
    CHECK(game.read().now == evening);
    game.advance(1ms);
    CHECK(game.read().now == evening + 1s);
    // Into the next day.
    game.advance(20min);
    CHECK(game.read().now == evening + 20min + 1s);
}

TEST_CASE("time that is shorter than one step is not lost") {
    Simulation game = start_in_the_evening();
    for (int count = 0; count < 1000; ++count) {
        game.advance(1ms);
    }
    CHECK(game.read().now == evening + 1s);
}

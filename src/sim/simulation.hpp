// The simulation: all rules of the game.
#pragma once

#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/texts.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::sim {

// What the player can see now.
struct Reading {
    // The output lines since the last read.
    std::vector<Line> new_lines;
    Line prompt;
};

// A running game. It never reads a clock, a file or the system: all that it
// needs comes in through these functions.
class Simulation {
  public:
    Simulation(Mission mission, Texts texts);

    // Runs one line, as the player typed it.
    void run(std::string_view line);

    [[nodiscard]] Reading read();

  private:
    void warn(std::string message);

    Mission mission_;
    Texts texts_;
    std::vector<Line> new_lines_;
};

} // namespace no_route_home::sim

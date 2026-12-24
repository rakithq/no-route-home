// The simulation: all rules of the game.
#pragma once

#include "sim/files.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/parse.hpp"
#include "sim/texts.hpp"

#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::sim {

// What the player can see now.
struct Reading {
    // The player cleared the screen: all output lines before `new_lines` go away.
    bool cleared = false;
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
    using Lines = std::vector<Line>;
    // The error is a message for the player.
    template <class T> using Result = std::expected<T, std::string>;

    struct Command;
    struct Call {
        const Command* command;
        // The words after the name of the command.
        std::vector<std::string> values;
        // The output goes to a different command.
        bool into_pipe;
    };

    // All commands, in the order of the help.
    static std::span<const Command> commands() noexcept;

    // Checks the full line before a command runs.
    [[nodiscard]] Result<std::vector<Call>> read_line(std::string_view line) const;
    [[nodiscard]] Result<const Command*> find_command(std::string_view name) const;
    [[nodiscard]] Result<Call> read_command(Words words, bool after_pipe) const;

    // The commands. `input` is the output of the command before.
    Result<Lines> help(const Call& call, const Lines& input);
    Result<Lines> ls(const Call& call, const Lines& input);
    Result<Lines> cd(const Call& call, const Lines& input);
    Result<Lines> cat(const Call& call, const Lines& input);
    Result<Lines> grep(const Call& call, const Lines& input);
    Result<Lines> rm(const Call& call, const Lines& input);
    Result<Lines> clear(const Call& call, const Lines& input);

    Result<Place> find(const Call& call, std::string_view path);
    Result<Place> find_folder(const Call& call, std::string_view path);
    Result<Place> find_file(const Call& call, std::string_view path);
    Result<Lines> read_file(const Call& call, std::string_view path);
    [[nodiscard]] std::string usage_of(const Command& command) const;
    [[nodiscard]] std::string file_message(Key key, const Call& call, std::string_view path) const;

    [[nodiscard]] const User& user() const noexcept { return mission_.laptop.users.front(); }
    [[nodiscard]] Line prompt() const;
    void warn(std::string message);

    Mission mission_;
    Texts texts_;
    // The absolute path of the folder where the shell works.
    std::string folder_;
    bool cleared_ = false;
    std::vector<Line> new_lines_;
};

} // namespace no_route_home::sim

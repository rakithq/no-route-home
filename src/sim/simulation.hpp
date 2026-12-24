// The simulation: all rules of the game.
#pragma once

#include "sim/files.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/parse.hpp"
#include "sim/texts.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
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
    // Empty while a slow command runs: the shell takes no line until the prompt is
    // back.
    Line prompt;
    // How much of the slow command is done. Empty when no slow command runs.
    Line progress;
    // The date and the time of the game clock.
    std::chrono::local_seconds now;
};

// What Tab can put in a line.
struct Completion {
    // The possible names for the word before the caret, in the order of the alphabet.
    // The name of a folder ends with a slash.
    std::vector<std::string> names;
    // The word starts at this byte of the line and ends at the caret.
    std::size_t start = 0;
    // What comes in its place: as much as all names have in common. After the full name
    // of a command or of a file, there is a space.
    std::string text;
};

// A running game. It never reads a clock, a file or the system: all that it
// needs comes in through these functions.
class Simulation {
  public:
    Simulation(Mission mission, Texts texts);
    ~Simulation() = default;
    Simulation(Simulation&&) = default;
    Simulation& operator=(Simulation&&) = default;
    // The connection points into the computers, so a copy is not correct.
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    // Runs one line, as the player typed it.
    void run(std::string_view line);

    // Stops the slow command, and the prompt is back.
    void stop();

    // Moves the game clock forward. The time is not less than 0.
    void advance(std::chrono::milliseconds time);

    [[nodiscard]] Reading read();

    // Completes the word that ends at the caret. `caret` is a number of bytes of the
    // line. With no possible name, all in the result is empty.
    [[nodiscard]] Completion complete(std::string_view line, std::size_t caret) const;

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

    // What a slow command has to do.
    struct SlowWork {
        std::uint64_t units;
        // Runs when all work is done, and gives the output of the command.
        std::function<Result<Lines>(Simulation&)> finish;
    };
    struct Task {
        // The slow command, and then the commands that read its output.
        std::vector<Call> calls;
        SlowWork slow_work;
        // The units that are done.
        std::uint64_t done;
    };

    // The words after `connect`.
    struct ConnectWords {
        std::string address;
        std::uint16_t port = 0;
        std::optional<std::string> user;
        std::optional<std::string> password;
    };
    struct Connection {
        Computer* computer;
        const User* user;
        // The absolute path of the folder where the shell works.
        std::string folder;
    };

    // All commands, in the order of the help.
    static std::span<const Command> commands() noexcept;

    // Checks the full line before a command runs.
    [[nodiscard]] Result<std::vector<Call>> read_line(std::string_view line) const;
    [[nodiscard]] Result<const Command*> find_command(std::string_view name) const;
    [[nodiscard]] Result<Call> read_command(Words words, bool after_pipe) const;

    // The names of the commands that can be there.
    static std::vector<std::string> command_names(bool after_pipe);
    // All names that can be in the place of the word. `folder` is the part of the word up
    // to its last slash.
    [[nodiscard]] std::vector<std::string> possible_names(const LastWord& word,
                                                          std::string_view folder) const;

    // The commands. `input` is the output of the command before.
    Result<Lines> help(const Call& call, const Lines& input);
    Result<Lines> ls(const Call& call, const Lines& input);
    Result<Lines> cd(const Call& call, const Lines& input);
    Result<Lines> cat(const Call& call, const Lines& input);
    Result<Lines> grep(const Call& call, const Lines& input);
    Result<Lines> rm(const Call& call, const Lines& input);
    Result<Lines> clear(const Call& call, const Lines& input);

    Result<Lines> disconnect(const Call& call, const Lines& input);

    // The slow commands. An error here comes before the work starts.
    Result<SlowWork> scan(const Call& call);
    Result<SlowWork> connect(const Call& call);
    Result<SlowWork> get(const Call& call);

    // The end of a scan.
    Result<Lines> list_services(std::string_view address);
    // The end of a connect.
    Result<Lines> open_connection(const ConnectWords& words);

    // The end of a get.
    Result<Lines> save_loot(const File& file);

    [[nodiscard]] Result<ConnectWords> read_connect_words(const Call& call) const;
    // Finds the user that a login gives. The error is a message for the player.
    [[nodiscard]] Result<const User*> let_in(const Computer& computer, const Service& service,
                                             const ConnectWords& words) const;
    // Writes the log of a new connection.
    void write_log(Computer& computer, const User& user) const;

    // Sends the output of the first command through the other ones, and shows it.
    void finish_line(std::span<const Call> calls, Result<Lines> output);
    // Does all that happens in one step of the clock.
    void step();
    [[nodiscard]] Part way_in(Access access) const;
    // A message about a computer. `command` is the name of the command.
    [[nodiscard]] std::string net_message(Key key, std::string_view command,
                                          std::string_view address) const;
    // Null when no computer has the address.
    [[nodiscard]] Computer* find_computer(std::string_view address);

    [[nodiscard]] Result<Place> find(const Call& call, std::string_view path) const;
    [[nodiscard]] Result<Place> find_folder(const Call& call, std::string_view path) const;
    [[nodiscard]] Result<Place> find_file(const Call& call, std::string_view path) const;
    [[nodiscard]] Result<Lines> read_file(const Call& call, std::string_view path) const;
    [[nodiscard]] std::string usage_of(const Command& command) const;
    [[nodiscard]] std::string missing_word(const Command& command) const;
    [[nodiscard]] std::string extra_word(const Command& command, std::string_view word) const;
    [[nodiscard]] std::string file_message(Key key, const Call& call, std::string_view path) const;

    // Where the file commands work: on the connected computer, or on the laptop.
    [[nodiscard]] Computer& computer() noexcept;
    [[nodiscard]] const Computer& computer() const noexcept;
    [[nodiscard]] const User& user() const noexcept;
    [[nodiscard]] std::string& folder() noexcept;
    [[nodiscard]] const std::string& folder() const noexcept;
    [[nodiscard]] Line prompt() const;
    [[nodiscard]] Line progress() const;
    [[nodiscard]] std::chrono::local_seconds now() const;
    void warn(std::string message);

    Mission mission_;
    Texts texts_;
    // The absolute path of the folder on the laptop where the shell works.
    std::string folder_;
    std::optional<Connection> connection_;
    // The time since the start of the game, in full steps.
    std::chrono::milliseconds time_{0};
    // The time that is not a full step yet.
    std::chrono::milliseconds rest_{0};
    // The task that keeps the shell busy.
    std::optional<Task> foreground_;
    bool cleared_ = false;
    std::vector<Line> new_lines_;
};

} // namespace no_route_home::sim

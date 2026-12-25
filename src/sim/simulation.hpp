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
#include <variant>
#include <vector>

namespace no_route_home::sim {

// All that takes time moves in steps of this length.
constexpr std::chrono::milliseconds step_length{10};

// The computer that the laptop is connected to.
struct OpenConnection {
    std::string name;
    std::string address;
    Crossing crossing;
};

enum class TraceState : std::uint8_t {
    // It did not start yet.
    quiet,
    running,
    // It started, but the connection is closed.
    stopped,
    // It has no time left.
    found,
};

struct TraceReading {
    TraceState state = TraceState::quiet;
    // The time until the trace finds the player, at its present speed. 0 when it is quiet.
    std::chrono::milliseconds time_left{0};
    // The part of its way that the trace did, from 0 to `full_way`.
    std::uint32_t way = 0;
};

constexpr std::uint32_t full_way = 10'000;

struct GoalReading {
    std::string text;
    // This goal and all goals before it are done.
    bool done = false;
};

struct JobReading {
    std::string title;
    std::string text;
    std::vector<GoalReading> goals;
};

// The player did all goals.
struct Complete {
    // The time since the start of the mission.
    std::chrono::seconds time_used;
    // One or more traces started.
    bool trace_started;
};

enum class TraceCause : std::uint8_t {
    // The start delay was over.
    time,
    noise,
};

// The trace found the player.
struct Found {
    TraceCause cause;
    // The number of noisy commands that made it faster.
    std::int64_t more_noise;
    // The text of the first goal that was not done. Empty without a job.
    std::string open_goal;
};

using Ending = std::variant<Complete, Found>;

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
    std::optional<OpenConnection> connection;
    // The trace of the connected computer. With no open connection, the one of the computer
    // with the last connection.
    TraceReading trace;
    // All is empty when the mission has no job.
    JobReading job;
    // Empty until the mission ends. Then nothing changes any more: no command runs, and the
    // time stands still.
    std::optional<Ending> ending;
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

    // Moves the game clock forward, until the mission ends. The time is not less than 0.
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
        // The computer of a scan, until its trace counts the noise. Null for no noise.
        const Computer* noisy_for = nullptr;
    };
    struct Task {
        // A task in the background has a number from 1. The task that keeps the shell busy
        // has the number 0.
        std::uint32_t number;
        // The line of the player, without &.
        std::string line;
        // The slow command, and then the commands that read its output.
        std::vector<Call> calls;
        SlowWork slow_work;
        // The work that is done, in small parts of a unit.
        std::uint64_t done = 0;
        // Its shares of the speed.
        std::uint64_t shares = 1;
    };
    // A line that is correct.
    struct Order {
        std::vector<Call> calls;
        bool background;
    };

    // The words after `connect`.
    struct ConnectWords {
        std::string address;
        std::uint16_t port = 0;
        std::optional<std::string> user;
        std::optional<std::string> password;
    };
    // What a login gives.
    struct Entry {
        const User* user;
        // The player used a weakness.
        bool noisy;
    };
    enum class Refusal : std::uint8_t { login_needed, wrong_login };
    // The search for the player that starts from one computer.
    struct Trace {
        const Computer* computer = nullptr;
        std::chrono::milliseconds delay_left{0};
        // Empty until it starts.
        std::optional<TraceCause> cause = std::nullopt;
        // The parts of its way that it does in each millisecond: 2 at the start, and 1 more
        // for each noisy command. Thus each one adds half of the first speed.
        std::int64_t speed = 0;
        std::int64_t length = 0;
        std::int64_t way_left = length;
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
    [[nodiscard]] Result<Order> read_line(std::string_view line) const;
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

    Result<Lines> tasks(const Call& call, const Lines& input);
    Result<Lines> first(const Call& call, const Lines& input);
    Result<Lines> wait(const Call& call, const Lines& input);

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
    // Finds the user that a login gives.
    [[nodiscard]] static std::expected<Entry, Refusal>
    let_in(const Computer& computer, const Service& service, const ConnectWords& words);
    // Writes the log of a new connection.
    void write_log(Computer& computer, const User& user) const;

    // Runs the line, while the mission goes on.
    void run_line(std::string_view line);
    // Sends the output of the first command through the other ones, and shows it.
    void finish_line(std::span<const Call> calls, Result<Lines> output);
    // Does all that happens in one step of the clock. The result is true when a `wait`
    // stops here.
    bool step();
    // Moves all tasks by one step. The result is true when one of them finishes.
    bool finish_tasks();
    void make_traces();
    // A noisy command starts the trace of the connected computer. It makes a trace that
    // started before faster. In all other cases, the noise does not count, and the result
    // is false.
    bool make_noise(const Computer& computer);
    // Moves the trace of the open connection by one step. The result is true when a
    // `wait` stops here.
    bool move_trace(Trace& trace);
    void start_trace(Trace& trace, TraceCause cause);
    // The end of a trace: all tasks stop, the connection closes, and the mission is lost.
    void find_player(const Trace& trace);
    // The text of a job, with the addresses of the computers.
    [[nodiscard]] std::string job_text(Key key) const;
    [[nodiscard]] bool is_true(const Goal& goal) const;
    // Marks the goals that are done now.
    void mark_goals();
    // Ends the mission when the player did all goals.
    void end_when_complete();
    // Null when the computer has no trace.
    [[nodiscard]] Trace* trace_of(const Computer& computer);
    [[nodiscard]] TraceReading read_trace() const;
    // The trace runs, and its clock shows 15 seconds or less.
    [[nodiscard]] bool is_trace_near() const;
    // The message for a `wait` then.
    [[nodiscard]] std::string trace_near_message() const;
    [[nodiscard]] static bool needs_connection(const Task& task) noexcept;
    // All the work of the task, in small parts of a unit.
    [[nodiscard]] static std::uint64_t work_of(const Task& task) noexcept;
    // The shares of all tasks.
    [[nodiscard]] std::uint64_t all_shares() const;
    // The work that this task gets in one step, in small parts of a unit.
    [[nodiscard]] std::uint64_t speed_of(const Task& task, std::uint64_t all_shares) const;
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
    // The example for the help, with an address of this mission.
    [[nodiscard]] std::string example_of(const Command& command) const;
    [[nodiscard]] std::string missing_word(const Command& command) const;
    [[nodiscard]] std::string extra_word(const Command& command, std::string_view word) const;
    [[nodiscard]] std::string file_message(Key key, const Call& call, std::string_view path) const;
    // How much is done, and the time that is left when the speed does not change.
    [[nodiscard]] std::string progress_of(const Task& task) const;
    // A line about a task in the background.
    [[nodiscard]] Line task_line(Key key, const Task& task) const;

    // The task that keeps the shell busy, or null.
    [[nodiscard]] const Task* foreground() const noexcept;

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
    // One for each of the other computers.
    std::vector<Trace> traces_;
    // The computer of the last connection, also when it is closed.
    const Computer* last_computer_ = nullptr;
    JobReading job_;
    std::optional<Ending> ending_;
    // The time since the start of the game, in full steps.
    std::chrono::milliseconds time_{0};
    // The time that is not a full step yet.
    std::chrono::milliseconds rest_{0};
    // In the order of their start. The task that keeps the shell busy is the last one,
    // because no other one can start while it runs.
    std::vector<Task> tasks_;
    // The number of the last task that started in the background.
    std::uint32_t last_number_ = 0;
    bool cleared_ = false;
    std::vector<Line> new_lines_;
};

} // namespace no_route_home::sim

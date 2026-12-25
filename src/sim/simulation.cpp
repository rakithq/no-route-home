#include "sim/simulation.hpp"

#include "sim/files.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/parse.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <iterator>
#include <optional>
#include <ratio>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace no_route_home::sim {

namespace {

// The only command that reads the output of the command before it.
constexpr std::string_view reader = "grep";

// The speed of the laptop, in units of work.
constexpr std::uint64_t units_of_second = 100;
constexpr std::uint64_t units_of_step = units_of_second * step_length / std::chrono::seconds{1};
static_assert(units_of_step > 0);

// Tasks share the speed, so they count their work in small parts of a unit. All numbers
// from 1 to 16 divide this one, so that equal tasks with up to 16 shares finish in the
// same step.
constexpr std::uint64_t parts_of_unit = 720'720;
constexpr std::uint64_t parts_of_step = units_of_step * parts_of_unit;

// The shares of the speed after `first`. All other tasks have one.
constexpr std::uint64_t shares_of_first = 3;

// The longest time for `wait`.
constexpr std::chrono::seconds longest_wait{3600};

std::vector<Line> split_lines(std::string_view text) {
    std::vector<Line> lines;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        lines.push_back(line_of(std::string(text.substr(0, end))));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return lines;
}

std::string text_of(const Line& line) {
    std::string text;
    for (const Part& part : line) {
        text += part.text;
    }
    return text;
}

// A character in UTF-8 has one first byte, and possibly some next bytes.
bool is_next_byte(char byte) noexcept {
    constexpr unsigned mask = 0xC0;
    constexpr unsigned next = 0x80;
    return (static_cast<unsigned char>(byte) & mask) == next;
}

// The start that all names have in common. The names are in the order of the alphabet, so
// the first and the last one have the least in common.
std::string common_start(const std::vector<std::string>& names) {
    const std::string& first = names.front();
    const std::string& last = names.back();
    auto size = static_cast<std::size_t>(std::ranges::mismatch(first, last).in1 - first.begin());
    // Two characters can have the same first byte.
    while (size < first.size() && is_next_byte(first[size])) {
        --size;
    }
    return first.substr(0, size);
}

// The time in seconds, for example "7.3". It is rounded up, so that a task that runs
// never shows 0.0.
std::string seconds_of(std::chrono::milliseconds time) {
    using Tenths = std::chrono::duration<std::int64_t, std::deci>;
    const std::int64_t tenths = std::chrono::ceil<Tenths>(time).count();
    return std::format("{}.{}", tenths / std::deci::den, tenths % std::deci::den);
}

// What Tab can complete.
enum class NameKind : std::uint8_t { none, commands, folders, files_and_folders };

} // namespace

struct Simulation::Command {
    std::string_view name;
    std::size_t min_values;
    std::size_t max_values;
    // Each command has one of these two: `start` is for a slow command.
    Result<Lines> (Simulation::*run)(const Call& call, const Lines& input) = nullptr;
    Result<SlowWork> (Simulation::*start)(const Call& call) = nullptr;
    // The command can be before |.
    bool can_write_into_pipe = true;
    // The command can have & at the end of its line.
    bool can_run_in_background = true;
    // A disconnect stops the command.
    bool needs_connection = false;
    // The names that its last value can have.
    NameKind name_kind = NameKind::none;
    // One line each: how to write it, what it does, and what else to know.
    Key usage;
    Key help;
    Key more;
    // {address} is a place for an address.
    std::string_view example;
    // When the command is noisy. Empty for a command that is never noisy.
    std::optional<Key> noise = std::nullopt;
};

std::span<const Simulation::Command> Simulation::commands() noexcept {
    static constexpr std::array all{
        Command{
            .name = "help",
            .min_values = 0,
            .max_values = 1,
            .run = &Simulation::help,
            .name_kind = NameKind::commands,
            .usage = Key{"help.usage"},
            .help = Key{"help.help"},
            .more = Key{"help.more"},
            .example = "help ls",
        },
        Command{
            .name = "ls",
            .min_values = 0,
            .max_values = 1,
            .run = &Simulation::ls,
            .name_kind = NameKind::folders,
            .usage = Key{"ls.usage"},
            .help = Key{"ls.help"},
            .more = Key{"ls.more"},
            .example = "ls music",
        },
        Command{
            .name = "cd",
            .min_values = 0,
            .max_values = 1,
            .run = &Simulation::cd,
            .name_kind = NameKind::folders,
            .usage = Key{"cd.usage"},
            .help = Key{"cd.help"},
            .more = Key{"cd.more"},
            .example = "cd music",
        },
        Command{
            .name = "cat",
            .min_values = 1,
            .max_values = 1,
            .run = &Simulation::cat,
            .name_kind = NameKind::files_and_folders,
            .usage = Key{"cat.usage"},
            .help = Key{"cat.help"},
            .more = Key{"cat.more"},
            .example = "cat notes.txt",
        },
        Command{
            .name = reader,
            .min_values = 2,
            .max_values = 2,
            .run = &Simulation::grep,
            .name_kind = NameKind::files_and_folders,
            .usage = Key{"grep.usage"},
            .help = Key{"grep.help"},
            .more = Key{"grep.more"},
            .example = "cat notes.txt | grep door",
        },
        Command{
            .name = "rm",
            .min_values = 1,
            .max_values = 1,
            .run = &Simulation::rm,
            .name_kind = NameKind::files_and_folders,
            .usage = Key{"rm.usage"},
            .help = Key{"rm.help"},
            .more = Key{"rm.more"},
            .example = "rm music/old-demo.mp3",
        },
        Command{
            .name = "scan",
            .min_values = 1,
            .max_values = 1,
            .start = &Simulation::scan,
            .usage = Key{"scan.usage"},
            .help = Key{"scan.help"},
            .more = Key{"scan.more"},
            .example = "scan {address}",
            .noise = Key{"scan.noise"},
        },
        Command{
            .name = "connect",
            .min_values = 2,
            .max_values = 6,
            .start = &Simulation::connect,
            .can_write_into_pipe = false,
            .can_run_in_background = false,
            .usage = Key{"connect.usage"},
            .help = Key{"connect.help"},
            .more = Key{"connect.more"},
            .example = "connect {address} 80",
            .noise = Key{"connect.noise"},
        },
        Command{
            .name = "disconnect",
            .min_values = 0,
            .max_values = 0,
            .run = &Simulation::disconnect,
            .usage = Key{"disconnect.usage"},
            .help = Key{"disconnect.help"},
            .more = Key{"disconnect.more"},
            .example = "disconnect",
        },
        Command{
            .name = "get",
            .min_values = 1,
            .max_values = 1,
            .start = &Simulation::get,
            .can_write_into_pipe = false,
            .needs_connection = true,
            .name_kind = NameKind::files_and_folders,
            .usage = Key{"get.usage"},
            .help = Key{"get.help"},
            .more = Key{"get.more"},
            .example = "get readme.txt",
        },
        Command{
            .name = "tasks",
            .min_values = 0,
            .max_values = 0,
            .run = &Simulation::tasks,
            .usage = Key{"tasks.usage"},
            .help = Key{"tasks.help"},
            .more = Key{"tasks.more"},
            .example = "tasks",
        },
        Command{
            .name = "first",
            .min_values = 1,
            .max_values = 1,
            .run = &Simulation::first,
            .usage = Key{"first.usage"},
            .help = Key{"first.help"},
            .more = Key{"first.more"},
            .example = "first 2",
        },
        Command{
            .name = "wait",
            .min_values = 0,
            .max_values = 1,
            .run = &Simulation::wait,
            .usage = Key{"wait.usage"},
            .help = Key{"wait.help"},
            .more = Key{"wait.more"},
            .example = "wait 30",
        },
        Command{
            .name = "clear",
            .min_values = 0,
            .max_values = 0,
            .run = &Simulation::clear,
            .usage = Key{"clear.usage"},
            .help = Key{"clear.help"},
            .more = Key{"clear.more"},
            .example = "clear",
        },
    };
    return all;
}

Simulation::Simulation(Mission mission, Texts texts)
    : mission_(std::move(mission)), texts_(std::move(texts)),
      folder_(mission_.laptop.users.front().home) {
    make_traces();
    if (mission_.job) {
        job_ = {
            .title = job_text(mission_.job->title),
            .text = job_text(mission_.job->text),
            .goals = {},
        };
        for (const Goal& goal : mission_.job->goals) {
            job_.goals.push_back({.text = job_text(goal.text)});
        }
    }
    new_lines_.push_back({
        {.text = texts_.get(Key{"start.help"}) + " ", .style = Style::dim},
        {.text = "help", .style = Style::command},
    });
}

void Simulation::run(std::string_view line) {
    if (ending_ || foreground() != nullptr) {
        return;
    }
    run_line(line);
    mark_goals();
    end_when_complete();
}

void Simulation::run_line(std::string_view line) {
    Line typed = prompt();
    typed.push_back({.text = std::string(line), .style = Style::command});
    new_lines_.push_back(std::move(typed));

    Result<Order> order = read_line(line);
    if (!order) {
        warn(std::move(order.error()));
        return;
    }
    if (order->calls.empty()) {
        return;
    }
    const Call& first = order->calls.front();
    if (first.command->start == nullptr) {
        finish_line(order->calls, (this->*first.command->run)(first, {}));
        return;
    }
    Result<SlowWork> slow_work = (this->*first.command->start)(first);
    if (!slow_work) {
        warn(std::move(slow_work.error()));
        return;
    }
    line.remove_prefix(line.find_first_not_of(' '));
    const Task& task = tasks_.emplace_back(Task{
        .number = order->background ? ++last_number_ : 0,
        .line = std::string(line.substr(0, line.find_last_not_of(" &") + 1)),
        .calls = std::move(order->calls),
        .slow_work = std::move(*slow_work),
    });
    if (order->background) {
        new_lines_.push_back(task_line(Key{"task.started"}, task));
    }
}

void Simulation::finish_line(std::span<const Call> calls, Result<Lines> output) {
    for (const Call& call : calls.subspan(1)) {
        if (output) {
            output = (this->*call.command->run)(call, *output);
        }
    }
    if (!output) {
        warn(std::move(output.error()));
        return;
    }
    std::ranges::move(*output, std::back_inserter(new_lines_));
}

void Simulation::stop() {
    const Task* const task = foreground();
    if (task == nullptr) {
        return;
    }
    const std::string_view name = task->calls.front().command->name;
    new_lines_.push_back(
        line_of(texts_.get(Key{"task.stopped"}, {{.place = "command", .text = name}}), Style::dim));
    tasks_.pop_back();
}

Reading Simulation::read() {
    std::optional<OpenConnection> connection;
    if (connection_) {
        const Computer& computer = *connection_->computer;
        connection = {
            .name = computer.name,
            .address = computer.address,
            .crossing = computer.crossing,
        };
    }
    return {
        .cleared = std::exchange(cleared_, false),
        .new_lines = std::exchange(new_lines_, {}),
        .prompt = foreground() != nullptr ? Line{} : prompt(),
        .progress = progress(),
        .now = now(),
        .connection = std::move(connection),
        .trace = read_trace(),
        .job = job_,
        .ending = ending_,
    };
}

void Simulation::advance(std::chrono::milliseconds time) {
    for (rest_ += time; rest_ >= step_length && !ending_; rest_ -= step_length) {
        step();
    }
}

bool Simulation::step() {
    time_ += step_length;
    // A connection that opens in this step was not open during it.
    Trace* const trace = connection_ ? trace_of(*connection_->computer) : nullptr;
    const bool finished = finish_tasks();
    if (finished) {
        mark_goals();
    }
    const bool stops = trace != nullptr && move_trace(*trace);
    if (finished) {
        end_when_complete();
    }
    return stops || finished;
}

bool Simulation::finish_tasks() {
    const std::uint64_t shares = all_shares();
    for (Task& task : tasks_) {
        task.done += speed_of(task, shares);
    }
    const auto runs = [](const Task& task) { return task.done < work_of(task); };
    if (std::ranges::all_of(tasks_, runs)) {
        return false;
    }
    const auto end = std::ranges::stable_partition(tasks_, runs);
    const std::vector<Task> finished(std::move_iterator(end.begin()),
                                     std::move_iterator(end.end()));
    tasks_.erase(end.begin(), end.end());
    for (const Task& task : finished) {
        if (task.number > 0) {
            new_lines_.push_back(task_line(Key{"task.finished"}, task));
        }
        finish_line(task.calls, task.slow_work.finish(*this));
    }
    return true;
}

std::uint64_t Simulation::work_of(const Task& task) noexcept {
    return task.slow_work.units * parts_of_unit;
}

bool Simulation::needs_connection(const Task& task) noexcept {
    return task.calls.front().command->needs_connection;
}

std::uint64_t Simulation::all_shares() const {
    std::uint64_t shares = 0;
    for (const Task& task : tasks_) {
        shares += task.shares;
    }
    return shares;
}

std::uint64_t Simulation::speed_of(const Task& task, std::uint64_t all_shares) const {
    const std::uint64_t speed = parts_of_step / all_shares * task.shares;
    // The rest of the division goes to the task with the lowest number.
    return &task == &tasks_.front() ? speed + (parts_of_step % all_shares) : speed;
}

const Simulation::Task* Simulation::foreground() const noexcept {
    return tasks_.empty() || tasks_.back().number > 0 ? nullptr : &tasks_.back();
}

Line Simulation::task_line(Key key, const Task& task) const {
    std::string text = texts_.get(key, {
                                           {.place = "number", .text = std::to_string(task.number)},
                                           {.place = "line", .text = task.line},
                                       });
    return line_of(std::move(text), Style::dim);
}

std::chrono::local_seconds Simulation::now() const {
    return mission_.start + std::chrono::floor<std::chrono::seconds>(time_);
}

Simulation::Result<Simulation::Order> Simulation::read_line(std::string_view line) const {
    std::expected<ParsedLine, ParseError> parsed = parse(line);
    if (!parsed) {
        switch (parsed.error().kind) {
        case ParseError::Kind::unknown_sign:
            return std::unexpected(texts_.get(
                Key{"shell.sign"}, {{.place = "sign", .text = {&parsed.error().sign, 1}}}));
        case ParseError::Kind::open_quote:
            return std::unexpected(texts_.get(Key{"shell.open_quote"}));
        case ParseError::Kind::empty_command:
            return std::unexpected(texts_.get(Key{"shell.empty_command"}));
        case ParseError::Kind::not_at_end:
            return std::unexpected(texts_.get(Key{"shell.not_at_end"}));
        }
    }
    std::vector<Call> calls;
    for (Words& words : parsed->commands) {
        Result<Call> call = read_command(std::move(words), !calls.empty());
        if (!call) {
            return std::unexpected(std::move(call.error()));
        }
        if (!calls.empty()) {
            const Command& before = *calls.back().command;
            if (!before.can_write_into_pipe) {
                return std::unexpected(
                    texts_.get(Key{"shell.no_pipe"}, {{.place = "command", .text = before.name}}));
            }
            calls.back().into_pipe = true;
        }
        calls.push_back(std::move(*call));
    }
    if (parsed->background && !calls.front().command->can_run_in_background) {
        return std::unexpected(
            texts_.get(Key{"task.not_in_background"},
                       {{.place = "command", .text = calls.front().command->name}}));
    }
    return Order{.calls = std::move(calls), .background = parsed->background};
}

Simulation::Result<const Simulation::Command*>
Simulation::find_command(std::string_view name) const {
    for (const Command& command : commands()) {
        if (command.name == name) {
            return &command;
        }
    }
    return std::unexpected(
        texts_.get(Key{"shell.unknown_command"}, {{.place = "command", .text = name}}));
}

Simulation::Result<Simulation::Call> Simulation::read_command(Words words, bool after_pipe) const {
    const std::string& name = words.front();
    const Result<const Command*> found = find_command(name);
    if (!found) {
        return std::unexpected(found.error());
    }
    const Command* const command = *found;
    if (after_pipe && command->name != reader) {
        return std::unexpected(
            texts_.get(Key{"shell.no_input"},
                       {{.place = "command", .text = name}, {.place = "reader", .text = reader}}));
    }
    // After |, the output of the command before is there in place of the file.
    const std::size_t from_pipe = after_pipe ? 1 : 0;
    const std::size_t count = words.size() - 1;
    if (count + from_pipe < command->min_values) {
        return std::unexpected(missing_word(*command));
    }
    if (count + from_pipe > command->max_values) {
        return std::unexpected(extra_word(*command, words[command->max_values - from_pipe + 1]));
    }
    words.erase(words.begin());
    return Call{.command = command, .values = std::move(words), .into_pipe = false};
}

std::vector<std::string> Simulation::command_names(bool after_pipe) {
    std::vector<std::string> names;
    for (const Command& command : commands()) {
        if (!after_pipe || command.name == reader) {
            names.emplace_back(command.name);
        }
    }
    std::ranges::sort(names);
    return names;
}

std::vector<std::string> Simulation::possible_names(const LastWord& word,
                                                    std::string_view folder) const {
    NameKind kind = NameKind::commands;
    if (!word.before.empty()) {
        const Result<const Command*> command = find_command(word.before.front());
        // After |, no command reads a file.
        const bool has_names =
            command && !word.after_pipe && word.before.size() == (*command)->max_values;
        kind = has_names ? (*command)->name_kind : NameKind::none;
    }
    if (kind == NameKind::none || (kind == NameKind::commands && !folder.empty())) {
        return {};
    }
    if (kind == NameKind::commands) {
        return command_names(word.after_pipe);
    }
    // Without the right to read the folder, there is no place.
    const std::expected<Place, PathError> place =
        find_place(computer().root, user(), this->folder(), folder.empty() ? "." : folder);
    if (!place) {
        return {};
    }
    std::vector<std::string> names = names_in(*place->folder);
    if (kind == NameKind::folders) {
        std::erase_if(names, [](const std::string& name) { return !name.ends_with('/'); });
    }
    return names;
}

Completion Simulation::complete(std::string_view line, std::size_t caret) const {
    const std::expected<LastWord, ParseError> word = last_word(line.substr(0, caret));
    if (!word) {
        return {};
    }
    const std::string_view text = word->text;
    const std::string_view folder = text.substr(0, text.rfind('/') + 1);
    const std::string_view typed = text.substr(folder.size());
    std::vector<std::string> names = possible_names(*word, folder);
    std::erase_if(names, [typed](const std::string& name) { return !name.starts_with(typed); });
    if (names.empty()) {
        return {};
    }
    std::string full = std::string(folder) + common_start(names);
    const bool finished = names.size() == 1 && !full.ends_with('/');
    const std::string_view after = line.substr(caret);
    if (word->in_quotes && after.starts_with('"')) {
        // The double quotes of the player are complete.
        full = "\"" + full;
        return {.names = std::move(names), .start = word->start, .text = std::move(full)};
    }
    if (word->in_quotes) {
        // The player closes the double quotes after a part of a name.
        full = "\"" + full + (finished ? "\"" : "");
    } else {
        full = write_word(full);
    }
    if (finished && !after.starts_with(' ')) {
        full += ' ';
    }
    return {.names = std::move(names), .start = word->start, .text = std::move(full)};
}

Simulation::Result<Simulation::Lines> Simulation::help(const Call& call, const Lines& /*input*/) {
    Lines lines;
    if (call.values.empty()) {
        std::size_t longest = 0;
        for (const Command& command : commands()) {
            longest = std::max(longest, command.name.size());
        }
        for (const Command& command : commands()) {
            const std::string spaces(longest + 3 - command.name.size(), ' ');
            lines.push_back({
                {.text = std::string(command.name) + spaces, .style = Style::command},
                {.text = texts_.get(command.help), .style = Style::normal},
            });
            if (command.noise) {
                lines.back().push_back(
                    {.text = "   " + texts_.get(Key{"help.noisy"}), .style = Style::warning});
            }
        }
        lines.push_back({
            {.text = texts_.get(Key{"help.about_one"}) + " ", .style = Style::dim},
            {.text = std::string(call.command->example), .style = Style::command},
        });
        return lines;
    }
    const Result<const Command*> found = find_command(call.values.front());
    if (!found) {
        return std::unexpected(found.error());
    }
    const Command& command = **found;
    lines.push_back({{.text = usage_of(command), .style = Style::command}});
    lines.push_back(line_of(texts_.get(command.help)));
    lines.push_back(line_of(texts_.get(command.more)));
    if (command.noise) {
        lines.push_back(line_of(texts_.get(*command.noise), Style::warning));
    }
    lines.push_back({
        {.text = texts_.get(Key{"help.example"}) + " ", .style = Style::dim},
        {.text = example_of(command), .style = Style::command},
    });
    return lines;
}

Simulation::Result<Simulation::Lines> Simulation::ls(const Call& call, const Lines& /*input*/) {
    const Result<Place> place = find_folder(call, call.values.empty() ? "." : call.values.front());
    if (!place) {
        return std::unexpected(place.error());
    }
    Lines lines;
    std::string row;
    for (const std::string& name : names_in(*place->folder)) {
        if (call.into_pipe) {
            lines.push_back(line_of(name));
        } else {
            row += (row.empty() ? "" : "   ") + name;
        }
    }
    if (!row.empty()) {
        lines.push_back(line_of(row));
    }
    return lines;
}

Simulation::Result<Simulation::Lines> Simulation::cd(const Call& call, const Lines& /*input*/) {
    Result<Place> place = find_folder(call, call.values.empty() ? "~" : call.values.front());
    if (!place) {
        return std::unexpected(std::move(place.error()));
    }
    folder() = std::move(place->folder_path);
    return {};
}

Simulation::Result<Simulation::Lines> Simulation::cat(const Call& call, const Lines& /*input*/) {
    return read_file(call, call.values.front());
}

Simulation::Result<Simulation::Lines> Simulation::grep(const Call& call, const Lines& input) {
    const bool has_file = call.values.size() > 1;
    Result<Lines> lines = has_file ? read_file(call, call.values[1]) : input;
    if (lines) {
        const std::string& word = call.values.front();
        std::erase_if(*lines, [&word](const Line& line) { return !text_of(line).contains(word); });
    }
    return lines;
}

Simulation::Result<Simulation::Lines> Simulation::rm(const Call& call, const Lines& /*input*/) {
    const std::string& path = call.values.front();
    const Result<Place> place = find_file(call, path);
    if (!place) {
        return std::unexpected(place.error());
    }
    if (!can_write(user(), place->folder_path)) {
        return std::unexpected(file_message(Key{"file.no_right_to_delete"}, call, path));
    }
    // A copy, because the files move.
    const std::string name = place->file->name;
    // The folder is there, so this only finds it.
    Folder& folder = make_folder(computer().root, place->folder_path);
    std::erase_if(folder.files, [&name](const File& file) { return file.name == name; });
    return {};
}

Simulation::Result<Simulation::Lines> Simulation::clear(const Call& /*call*/,
                                                        const Lines& /*input*/) {
    cleared_ = true;
    new_lines_.clear();
    return {};
}

Simulation::Result<Simulation::Lines> Simulation::tasks(const Call& /*call*/,
                                                        const Lines& /*input*/) {
    if (tasks_.empty()) {
        return Lines{line_of(texts_.get(Key{"task.none"}), Style::dim)};
    }
    struct Row {
        std::string number;
        std::string progress;
    };
    std::vector<Row> rows;
    std::size_t number = 0;
    std::size_t progress = 0;
    for (const Task& task : tasks_) {
        const Row& row = rows.emplace_back(
            Row{.number = std::format("[{}]", task.number), .progress = progress_of(task)});
        number = std::max(number, row.number.size());
        progress = std::max(progress, row.progress.size());
    }
    Lines lines;
    for (std::size_t index = 0; index < rows.size(); ++index) {
        lines.push_back({
            {.text = std::format("{:<{}}   ", rows[index].number, number), .style = Style::normal},
            {.text = std::format("{:<{}}   ", rows[index].progress, progress), .style = Style::dim},
            {.text = tasks_[index].line, .style = Style::command},
        });
    }
    return lines;
}

Simulation::Result<Simulation::Lines> Simulation::first(const Call& call, const Lines& /*input*/) {
    const std::string& word = call.values.front();
    const std::optional<std::uint32_t> number = read_number(word);
    const auto found =
        std::ranges::find_if(tasks_, [&number](const Task& task) { return task.number == number; });
    if (found == tasks_.end()) {
        return std::unexpected(
            texts_.get(Key{"first.no_task"}, {
                                                 {.place = "command", .text = call.command->name},
                                                 {.place = "number", .text = word},
                                             }));
    }
    for (Task& task : tasks_) {
        task.shares = 1;
    }
    found->shares = shares_of_first;
    return Lines{task_line(Key{"first.done"}, *found)};
}

Simulation::Result<Simulation::Lines> Simulation::wait(const Call& call, const Lines& /*input*/) {
    const std::chrono::milliseconds start = time_;
    if (is_trace_near()) {
        return std::unexpected(trace_near_message());
    }
    if (call.values.empty()) {
        if (tasks_.empty()) {
            return std::unexpected(texts_.get(Key{"wait.no_task"},
                                              {{.place = "command", .text = call.command->name}}));
        }
        while (!step()) {
        }
    } else {
        const std::string& word = call.values.front();
        const std::chrono::seconds time{read_number(word).value_or(0)};
        if (time < std::chrono::seconds{1} || time > longest_wait) {
            return std::unexpected(
                texts_.get(Key{"wait.not_a_time"},
                           {
                               {.place = "command", .text = call.command->name},
                               {.place = "word", .text = word},
                               {.place = "most", .text = std::to_string(longest_wait.count())},
                           }));
        }
        while (time_ < start + time && !step()) {
        }
    }
    Lines lines{
        line_of(
            texts_.get(Key{"wait.done"}, {{.place = "seconds", .text = seconds_of(time_ - start)}}),
            Style::dim),
    };
    if (is_trace_near()) {
        lines.push_back(line_of(trace_near_message(), Style::warning));
    }
    return lines;
}

std::string Simulation::trace_near_message() const {
    return texts_.get(Key{"wait.trace_near"},
                      {
                          {.place = "command", .text = "wait"},
                          {.place = "seconds", .text = seconds_of(read_trace().time_left)},
                      });
}

Simulation::Result<Place> Simulation::find(const Call& call, std::string_view path) const {
    const auto message = [&](PathError error) {
        switch (error) {
        case PathError::missing:
            return file_message(Key{"file.missing"}, call, path);
        case PathError::not_a_folder:
            return file_message(Key{"file.not_a_folder"}, call, path);
        case PathError::no_right_to_read:
            return file_message(Key{"file.no_right_to_read"}, call, path);
        }
        return std::string();
    };
    return find_place(computer().root, user(), folder(), path).transform_error(message);
}

Simulation::Result<Place> Simulation::find_folder(const Call& call, std::string_view path) const {
    Result<Place> place = find(call, path);
    if (place && place->file != nullptr) {
        return std::unexpected(file_message(Key{"file.not_a_folder"}, call, path));
    }
    return place;
}

Simulation::Result<Place> Simulation::find_file(const Call& call, std::string_view path) const {
    Result<Place> place = find(call, path);
    if (place && place->file == nullptr) {
        return std::unexpected(file_message(Key{"file.not_a_file"}, call, path));
    }
    return place;
}

Simulation::Result<Simulation::Lines> Simulation::read_file(const Call& call,
                                                            std::string_view path) const {
    const Result<Place> place = find_file(call, path);
    if (!place) {
        return std::unexpected(place.error());
    }
    if (const auto* const size = std::get_if<Kilobytes>(&place->file->content)) {
        return std::unexpected(texts_.get(
            Key{"file.no_text"}, {
                                     {.place = "command", .text = call.command->name},
                                     {.place = "file", .text = path},
                                     {.place = "size", .text = std::to_string(size->count)},
                                 }));
    }
    return split_lines(std::get<std::string>(place->file->content));
}

std::string Simulation::usage_of(const Command& command) const {
    return texts_.get(command.usage, {{.place = "command", .text = command.name}});
}

std::string Simulation::example_of(const Command& command) const {
    constexpr std::string_view place = "{address}";
    std::string example(command.example);
    if (const std::size_t start = example.find(place); start != std::string::npos) {
        const Computer& shown = mission_.others.empty() ? mission_.laptop : mission_.others.front();
        example.replace(start, place.size(), shown.address);
    }
    return example;
}

std::string Simulation::missing_word(const Command& command) const {
    return texts_.get(Key{"shell.missing_word"}, {
                                                     {.place = "command", .text = command.name},
                                                     {.place = "usage", .text = usage_of(command)},
                                                 });
}

std::string Simulation::extra_word(const Command& command, std::string_view word) const {
    return texts_.get(Key{"shell.extra_word"}, {
                                                   {.place = "command", .text = command.name},
                                                   {.place = "word", .text = word},
                                               });
}

std::string Simulation::file_message(Key key, const Call& call, std::string_view path) const {
    return texts_.get(
        key, {{.place = "command", .text = call.command->name}, {.place = "file", .text = path}});
}

Computer& Simulation::computer() noexcept {
    return connection_ ? *connection_->computer : mission_.laptop;
}

const Computer& Simulation::computer() const noexcept {
    return connection_ ? *connection_->computer : mission_.laptop;
}

const User& Simulation::user() const noexcept {
    return connection_ ? *connection_->user : mission_.laptop.users.front();
}

std::string& Simulation::folder() noexcept {
    return connection_ ? connection_->folder : folder_;
}

const std::string& Simulation::folder() const noexcept {
    return connection_ ? connection_->folder : folder_;
}

Line Simulation::prompt() const {
    const std::string& home = user().home;
    const std::string& name = connection_ ? connection_->computer->name : mission_.laptop.name;
    std::string folder = this->folder();
    if (folder == home || folder.starts_with(home + "/")) {
        folder.replace(0, home.size(), "~");
    }
    return {
        {
            .text = user().name + "@" + name + ":" + folder + "$ ",
            .style = Style::prompt,
        },
    };
}

Line Simulation::progress() const {
    const Task* const task = foreground();
    if (task == nullptr) {
        return {};
    }
    constexpr std::uint64_t bar_length = 40;
    const std::uint64_t work = work_of(*task);
    const auto bar = static_cast<std::size_t>(task->done * bar_length / work);
    return {
        {
            .text = std::format("[{:.<{}}] ", std::string(bar, '#'), bar_length),
            .style = Style::normal,
        },
        {.text = progress_of(*task), .style = Style::dim},
    };
}

std::string Simulation::progress_of(const Task& task) const {
    constexpr std::uint64_t percent = 100;
    const std::uint64_t work = work_of(task);
    const std::uint64_t speed = speed_of(task, all_shares());
    const std::uint64_t steps = (work - task.done + speed - 1) / speed;
    return texts_.get(Key{"task.progress"},
                      {
                          {.place = "percent", .text = std::to_string(task.done * percent / work)},
                          {
                              .place = "seconds",
                              .text = seconds_of(static_cast<std::int64_t>(steps) * step_length),
                          },
                      });
}

void Simulation::warn(std::string message) {
    new_lines_.push_back(line_of(std::move(message), Style::warning));
}

} // namespace no_route_home::sim

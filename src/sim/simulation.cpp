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

// All that takes time moves in steps of this length.
constexpr std::chrono::milliseconds step_length{10};

// The speed of the laptop, in units of work.
constexpr std::uint64_t units_of_second = 100;
constexpr std::uint64_t units_of_step = units_of_second * step_length / std::chrono::seconds{1};
static_assert(units_of_step > 0);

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
    // The names that its last value can have.
    NameKind name_kind = NameKind::none;
    // One line each: how to write it, what it does, and what else to know.
    Key usage;
    Key help;
    Key more;
    std::string_view example;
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
            .example = "scan 192.0.2.10",
        },
        Command{
            .name = "connect",
            .min_values = 2,
            .max_values = 6,
            .start = &Simulation::connect,
            .can_write_into_pipe = false,
            .usage = Key{"connect.usage"},
            .help = Key{"connect.help"},
            .more = Key{"connect.more"},
            .example = "connect 192.0.2.10 80",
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
            .name_kind = NameKind::files_and_folders,
            .usage = Key{"get.usage"},
            .help = Key{"get.help"},
            .more = Key{"get.more"},
            .example = "get readme.txt",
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
      folder_(mission_.laptop.users.front().home) {}

void Simulation::run(std::string_view line) {
    if (foreground_) {
        return;
    }
    Line typed = prompt();
    typed.push_back({.text = std::string(line), .style = Style::command});
    new_lines_.push_back(std::move(typed));

    Result<std::vector<Call>> calls = read_line(line);
    if (!calls) {
        warn(std::move(calls.error()));
        return;
    }
    if (calls->empty()) {
        return;
    }
    const Call& first = calls->front();
    if (first.command->start == nullptr) {
        finish_line(*calls, (this->*first.command->run)(first, {}));
        return;
    }
    Result<SlowWork> slow_work = (this->*first.command->start)(first);
    if (!slow_work) {
        warn(std::move(slow_work.error()));
        return;
    }
    foreground_ = Task{.calls = std::move(*calls), .slow_work = std::move(*slow_work), .done = 0};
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
    if (!foreground_) {
        return;
    }
    const std::string_view name = foreground_->calls.front().command->name;
    new_lines_.push_back(
        line_of(texts_.get(Key{"task.stopped"}, {{.place = "command", .text = name}}), Style::dim));
    foreground_.reset();
}

Reading Simulation::read() {
    return {
        .cleared = std::exchange(cleared_, false),
        .new_lines = std::exchange(new_lines_, {}),
        .prompt = foreground_ ? Line{} : prompt(),
        .progress = progress(),
        .now = now(),
    };
}

void Simulation::advance(std::chrono::milliseconds time) {
    for (rest_ += time; rest_ >= step_length; rest_ -= step_length) {
        time_ += step_length;
        step();
    }
}

void Simulation::step() {
    if (!foreground_) {
        return;
    }
    foreground_->done += units_of_step;
    if (foreground_->done >= foreground_->slow_work.units) {
        const Task task = std::move(*foreground_);
        foreground_.reset();
        finish_line(task.calls, task.slow_work.finish(*this));
    }
}

std::chrono::local_seconds Simulation::now() const {
    return mission_.start + std::chrono::floor<std::chrono::seconds>(time_);
}

Simulation::Result<std::vector<Simulation::Call>>
Simulation::read_line(std::string_view line) const {
    std::expected<std::vector<Words>, ParseError> commands = parse(line);
    if (!commands) {
        switch (commands.error().kind) {
        case ParseError::Kind::unknown_sign:
            return std::unexpected(texts_.get(
                Key{"shell.sign"}, {{.place = "sign", .text = {&commands.error().sign, 1}}}));
        case ParseError::Kind::open_quote:
            return std::unexpected(texts_.get(Key{"shell.open_quote"}));
        case ParseError::Kind::empty_command:
            return std::unexpected(texts_.get(Key{"shell.empty_command"}));
        }
    }
    std::vector<Call> calls;
    for (Words& words : *commands) {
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
    return calls;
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
    lines.push_back({
        {.text = texts_.get(Key{"help.example"}) + " ", .style = Style::dim},
        {.text = std::string(command.example), .style = Style::command},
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
    if (!foreground_) {
        return {};
    }
    constexpr std::uint64_t percent = 100;
    constexpr std::uint64_t bar_length = 40;
    constexpr std::uint64_t tenths_of_second = 10;
    const std::uint64_t work = foreground_->slow_work.units;
    const std::uint64_t done = foreground_->done;
    const auto bar = static_cast<std::size_t>(done * bar_length / work);
    // Rounded up, so that a task that runs never shows 0.0.
    const std::uint64_t left =
        (((work - done) * tenths_of_second) + units_of_second - 1) / units_of_second;
    const std::string numbers = texts_.get(
        Key{"task.progress"},
        {
            {.place = "percent", .text = std::to_string(done * percent / work)},
            {
                .place = "seconds",
                .text = std::format("{}.{}", left / tenths_of_second, left % tenths_of_second),
            },
        });
    return {
        {
            .text = std::format("[{:.<{}}] ", std::string(bar, '#'), bar_length),
            .style = Style::normal,
        },
        {.text = numbers, .style = Style::dim},
    };
}

void Simulation::warn(std::string message) {
    new_lines_.push_back(line_of(std::move(message), Style::warning));
}

} // namespace no_route_home::sim

#include "sim/simulation.hpp"

#include "sim/files.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/parse.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <iterator>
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

Line normal_line(std::string_view text) {
    return {{.text = std::string(text), .style = Style::normal}};
}

// The names of the files and folders, with a slash after the name of a folder.
std::vector<std::string> names_in(const Folder& folder) {
    std::vector<std::string> names;
    names.reserve(folder.files.size() + folder.folders.size());
    for (const File& file : folder.files) {
        names.push_back(file.name);
    }
    for (const Folder& inner : folder.folders) {
        names.push_back(inner.name + "/");
    }
    std::ranges::sort(names);
    return names;
}

std::vector<Line> split_lines(std::string_view text) {
    std::vector<Line> lines;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        lines.push_back(normal_line(text.substr(0, end)));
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

} // namespace

struct Simulation::Command {
    std::string_view name;
    std::size_t min_values;
    std::size_t max_values;
    Result<Lines> (Simulation::*run)(const Call& call, const Lines& input);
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
            .usage = Key{"rm.usage"},
            .help = Key{"rm.help"},
            .more = Key{"rm.more"},
            .example = "rm music/old-demo.mp3",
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
    : mission_(std::move(mission)), texts_(std::move(texts)), folder_(user().home) {}

void Simulation::run(std::string_view line) {
    Line typed = prompt();
    typed.push_back({.text = std::string(line), .style = Style::command});
    new_lines_.push_back(std::move(typed));

    const Result<std::vector<Call>> calls = read_line(line);
    if (!calls) {
        warn(calls.error());
        return;
    }
    Lines output;
    for (const Call& call : *calls) {
        Result<Lines> result = (this->*call.command->run)(call, output);
        if (!result) {
            warn(std::move(result.error()));
            return;
        }
        output = std::move(*result);
    }
    std::ranges::move(output, std::back_inserter(new_lines_));
}

Reading Simulation::read() {
    return {
        .cleared = std::exchange(cleared_, false),
        .new_lines = std::exchange(new_lines_, {}),
        .prompt = prompt(),
    };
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
        return std::unexpected(texts_.get(
            Key{"shell.missing_word"},
            {{.place = "command", .text = name}, {.place = "usage", .text = usage_of(*command)}}));
    }
    if (count + from_pipe > command->max_values) {
        return std::unexpected(
            texts_.get(Key{"shell.extra_word"},
                       {
                           {.place = "command", .text = name},
                           {.place = "word", .text = words[command->max_values - from_pipe + 1]},
                       }));
    }
    words.erase(words.begin());
    return Call{.command = command, .values = std::move(words), .into_pipe = false};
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
    lines.push_back(normal_line(texts_.get(command.help)));
    lines.push_back(normal_line(texts_.get(command.more)));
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
            lines.push_back(normal_line(name));
        } else {
            row += (row.empty() ? "" : "   ") + name;
        }
    }
    if (!row.empty()) {
        lines.push_back(normal_line(row));
    }
    return lines;
}

Simulation::Result<Simulation::Lines> Simulation::cd(const Call& call, const Lines& /*input*/) {
    Result<Place> place = find_folder(call, call.values.empty() ? "~" : call.values.front());
    if (!place) {
        return std::unexpected(std::move(place.error()));
    }
    folder_ = std::move(place->folder_path);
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
    std::erase_if(place->folder->files, [&name](const File& file) { return file.name == name; });
    return {};
}

Simulation::Result<Simulation::Lines> Simulation::clear(const Call& /*call*/,
                                                        const Lines& /*input*/) {
    cleared_ = true;
    new_lines_.clear();
    return {};
}

Simulation::Result<Place> Simulation::find(const Call& call, std::string_view path) {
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
    return find_place(mission_.laptop.root, user(), folder_, path).transform_error(message);
}

Simulation::Result<Place> Simulation::find_folder(const Call& call, std::string_view path) {
    Result<Place> place = find(call, path);
    if (place && place->file != nullptr) {
        return std::unexpected(file_message(Key{"file.not_a_folder"}, call, path));
    }
    return place;
}

Simulation::Result<Place> Simulation::find_file(const Call& call, std::string_view path) {
    Result<Place> place = find(call, path);
    if (place && place->file == nullptr) {
        return std::unexpected(file_message(Key{"file.not_a_file"}, call, path));
    }
    return place;
}

Simulation::Result<Simulation::Lines> Simulation::read_file(const Call& call,
                                                            std::string_view path) {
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
    return split_lines(*std::get_if<std::string>(&place->file->content));
}

std::string Simulation::usage_of(const Command& command) const {
    return texts_.get(command.usage, {{.place = "command", .text = command.name}});
}

std::string Simulation::file_message(Key key, const Call& call, std::string_view path) const {
    return texts_.get(
        key, {{.place = "command", .text = call.command->name}, {.place = "file", .text = path}});
}

Line Simulation::prompt() const {
    const std::string& home = user().home;
    std::string folder = folder_;
    if (folder == home || folder.starts_with(home + "/")) {
        folder.replace(0, home.size(), "~");
    }
    return {
        {
            .text = user().name + "@" + mission_.laptop.name + ":" + folder + "$ ",
            .style = Style::prompt,
        },
    };
}

void Simulation::warn(std::string message) {
    new_lines_.push_back({{.text = std::move(message), .style = Style::warning}});
}

} // namespace no_route_home::sim

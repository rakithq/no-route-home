// A small game to test the simulation, and its output as text.
#pragma once

#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace no_route_home::test {

using sim::File, sim::Folder, sim::Kilobytes, sim::Line, sim::Mission, sim::Part, sim::Simulation;

// Ann can read her home folder and /pub, and can write only in her home folder.
[[nodiscard]] inline Mission small_mission() {
    const Folder music{
        .name = "music",
        .folders = {},
        .files = {{.name = "song.mp3", .content = Kilobytes{12}}},
    };
    const Folder plans{
        .name = "my plans",
        .folders = {},
        .files = {{.name = "best plan.txt", .content = "sleep\n"}},
    };
    const Folder ann{
        .name = "ann",
        .folders = {music, plans},
        .files =
            {
                {.name = "todo.txt", .content = "buy milk\nbuy Milk; $5\n\nsell car"},
                {.name = "bills.txt", .content = ""},
            },
    };
    // The name of this folder starts with the name of the other one.
    const Folder anna{
        .name = "anna",
        .folders = {{.name = "private", .folders = {}, .files = {}}},
        .files = {{.name = "diary.txt", .content = "secret\n"}},
    };
    const Folder pub{
        .name = "pub",
        .folders = {},
        .files = {{.name = "news.txt", .content = "no news\n"}},
    };
    return {
        .laptop =
            {
                .name = "box",
                .address = "192.0.2.1",
                .root =
                    {
                        .name = "",
                        .folders =
                            {
                                {
                                    .name = "home",
                                    .folders =
                                        {ann, anna, {.name = "an", .folders = {}, .files = {}}},
                                    .files = {},
                                },
                                pub,
                            },
                        .files = {},
                    },
                .users =
                    {
                        {
                            .name = "ann",
                            .home = "/home/ann",
                            .can_read = {"/home/ann", "/pub"},
                            .can_write = {"/home/ann"},
                        },
                    },
                .services = {},
            },
        .others = {},
        .start = {},
        .work = {.scan = 800, .connect = 200},
    };
}

[[nodiscard]] inline Simulation start(Mission mission = small_mission()) {
    constexpr std::string_view texts = "shell.unknown_command = no command {command}\n"
                                       "shell.extra_word = {command} does not use {word}\n"
                                       "shell.missing_word = {command} needs more: {usage}\n"
                                       "shell.sign = no sign {sign}\n"
                                       "shell.open_quote = open quote\n"
                                       "shell.empty_command = empty command\n"
                                       "shell.not_at_end = & is not at the end\n"
                                       "shell.no_input = {command} cannot read, {reader} can\n"
                                       "help.example = Such as\n"
                                       "help.about_one = More with\n"
                                       "ls.usage = {command} [FOLDER]\n"
                                       "ls.help = Lists\n"
                                       "ls.more = No folder, no problem\n"
                                       "cat.usage = {command} FILE\n"
                                       "file.no_right_to_delete = {command}: keep {file}\n"
                                       "file.not_a_file = {command}: {file} is a folder\n"
                                       "file.no_text = {command}: {file} has {size} KB\n"
                                       "file.missing = {command}: no {file}\n"
                                       "file.not_a_folder = {command}: {file} is a file\n"
                                       "file.no_right_to_read = {command}: do not read {file}\n"
                                       "shell.no_pipe = {command} cannot write into |\n"
                                       "task.progress = {percent} %, {seconds} s\n"
                                       "task.stopped = {command} stopped\n"
                                       "task.started = {number} started: {line}\n"
                                       "task.finished = {number} finished: {line}\n"
                                       "task.stopped_too = {number} stopped: {line}\n"
                                       "task.not_in_background = {command} needs the shell\n"
                                       "task.none = nothing runs\n"
                                       "wait.done = waited {seconds} s\n"
                                       "wait.not_a_time = {command}: {word} is not 1 to {most}\n"
                                       "wait.no_task = {command}: for what?\n"
                                       "wait.trace_near = {command}: only {seconds} s\n"
                                       "trace.started = trace!\n"
                                       "trace.found = {address} found you\n"
                                       "first.done = {number} is first: {line}\n"
                                       "first.no_task = {command}: no task {number}\n"
                                       "net.no_computer = {command}: nobody at {address}\n"
                                       "scan.port = PORT\n"
                                       "scan.service = SERVICE\n"
                                       "scan.version = VERSION\n"
                                       "scan.way_in = WAY IN\n"
                                       "scan.no_ports = {address} has no port\n"
                                       "scan.open = open\n"
                                       "scan.login = login\n"
                                       "scan.weak = weak {user}\n"
                                       "connect.usage = {command} ADDRESS PORT\n"
                                       "connect.open_already = {command}: leave {address}\n"
                                       "connect.not_a_port = {command}: {port} is no port\n"
                                       "connect.no_port = {command}: {address} has no {port}\n"
                                       "connect.login_needed = {command}: who?\n"
                                       "connect.wrong_login = {command}: wrong login\n"
                                       "connect.done = {user} is on {address}\n"
                                       "connect.log = {time} {user} from {address}\n"
                                       "disconnect.done = left {address}\n"
                                       "get.done = got {file}\n"
                                       "net.no_connection = {command}: where?\n"
                                       "test.title = A photo\n"
                                       "test.text = {box} needs the photo of {depot}\n"
                                       "test.photo = get the photo\n"
                                       "test.no_log = leave no log on {depot}\n"
                                       "test.disconnect = leave\n";
    Simulation game(std::move(mission), sim::Texts(texts, [](std::string_view) {}));
    // The first line of a new game has its own test.
    static_cast<void>(game.read());
    return game;
}

// The line as text, with the first letter of the style before each part, for
// example "p[ann@box:~$ ]c[ls]".
[[nodiscard]] inline std::string show(const Line& line) {
    constexpr std::string_view letters = "pcndw";
    std::string all;
    for (const Part& part : line) {
        all += letters[static_cast<std::size_t>(part.style)];
        all += "[" + part.text + "]";
    }
    return all;
}

// The lines, each with a / at its end.
[[nodiscard]] inline std::string show(std::span<const Line> lines) {
    std::string all;
    for (const Line& line : lines) {
        all += show(line) + "/";
    }
    return all;
}

[[nodiscard]] inline std::string new_lines(Simulation& game) {
    return show(game.read().new_lines);
}

// The output of one line in a new game.
[[nodiscard]] inline std::string output_of(std::string_view line) {
    Simulation game = start();
    game.run(line);
    return new_lines(game);
}

// The output of the line, without the line itself.
[[nodiscard]] inline std::string answer(Simulation& game, std::string_view line) {
    game.run(line);
    const std::vector<Line> lines = game.read().new_lines;
    return lines.empty() ? "no line" : show(std::span(lines).subspan(1));
}

// The text of the prompt after the line.
[[nodiscard]] inline std::string prompt_after(Simulation& game, std::string_view line) {
    game.run(line);
    return game.read().prompt.front().text;
}

// The line after Tab, and then the possible names. A ^ is the caret.
[[nodiscard]] inline std::string tab(const Simulation& game, std::string_view line) {
    const std::size_t caret = line.find('^');
    std::string typed(line);
    typed.erase(caret, 1);
    const sim::Completion completion = game.complete(typed, caret);
    if (completion.names.empty()) {
        return "no name";
    }
    typed.replace(completion.start, caret - completion.start, completion.text + "^");
    std::string names;
    for (const std::string& name : completion.names) {
        names += (names.empty() ? "" : ", ") + name;
    }
    return typed + " [" + names + "]";
}

// The same in a new game.
[[nodiscard]] inline std::string tab(std::string_view line) {
    return tab(start(), line);
}

} // namespace no_route_home::test

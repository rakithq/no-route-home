#include "sim/simulation.hpp"

#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace no_route_home::sim {

namespace {

std::vector<std::string_view> split_words(std::string_view line) {
    std::vector<std::string_view> words;
    while (true) {
        line.remove_prefix(std::min(line.find_first_not_of(' '), line.size()));
        if (line.empty()) {
            return words;
        }
        const std::size_t end = std::min(line.find(' '), line.size());
        words.push_back(line.substr(0, end));
        line.remove_prefix(end);
    }
}

// The names of the files and folders, with a slash after the name of a folder.
std::string list(const Folder& folder) {
    std::vector<std::string> names = folder.files;
    for (const Folder& inner : folder.folders) {
        names.push_back(inner.name + "/");
    }
    std::ranges::sort(names);
    std::string text;
    for (const std::string& name : names) {
        text += text.empty() ? "" : "   ";
        text += name;
    }
    return text;
}

Line make_prompt(const Computer& computer) {
    return {{.text = computer.user + "@" + computer.name + ":~$ ", .style = Style::prompt}};
}

} // namespace

Simulation::Simulation(Mission mission, Texts texts)
    : mission_(std::move(mission)), texts_(std::move(texts)) {}

void Simulation::run(std::string_view line) {
    Line typed = make_prompt(mission_.laptop);
    typed.push_back({.text = std::string(line), .style = Style::command});
    new_lines_.push_back(std::move(typed));

    const std::vector<std::string_view> words = split_words(line);
    if (words.empty()) {
        return;
    }
    const std::string_view command = words.front();
    if (command != "ls") {
        warn(texts_.get(Key{"shell.unknown_command"}, {{.place = "command", .text = command}}));
    } else if (words.size() > 1) {
        warn(texts_.get(Key{"shell.extra_word"}, {
                                                     {.place = "command", .text = command},
                                                     {.place = "word", .text = words[1]},
                                                 }));
    } else if (std::string names = list(mission_.laptop.home); !names.empty()) {
        new_lines_.push_back({{.text = std::move(names), .style = Style::normal}});
    }
}

Reading Simulation::read() {
    return {.new_lines = std::exchange(new_lines_, {}), .prompt = make_prompt(mission_.laptop)};
}

void Simulation::warn(std::string message) {
    new_lines_.push_back({{.text = std::move(message), .style = Style::warning}});
}

} // namespace no_route_home::sim

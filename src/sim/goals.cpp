// The goals of a job, and the end of a complete mission.
#include "sim/files.hpp"
#include "sim/mission.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace no_route_home::sim {

namespace {

bool is_digit(char sign) noexcept {
    return sign >= '0' && sign <= '9';
}

// The text has this address, and not only as a part of a longer one, for example 192.0.2.1
// in 192.0.2.10. A dot after it can also be the end of a sentence.
bool shows_address(std::string_view text, std::string_view address) {
    for (std::size_t start = text.find(address); start != std::string_view::npos;
         start = text.find(address, start + 1)) {
        const std::string_view before = text.substr(0, start);
        std::string_view after = text.substr(start + address.size());
        after.remove_prefix(after.starts_with('.') ? 1 : 0);
        const bool has_more_before =
            !before.empty() && (is_digit(before.back()) || before.back() == '.');
        if (!has_more_before && (after.empty() || !is_digit(after.front()))) {
            return true;
        }
    }
    return false;
}

bool is_in_loot(const Computer& laptop, std::string_view name) {
    const User& player = laptop.users.front();
    const auto place = find_place(laptop.root, player, player.home, loot_folder);
    return place && std::ranges::contains(place->folder->files, name, &File::name);
}

bool has_log_of(const Computer& computer, std::string_view address) {
    // The game looks at the logs, so the rights of the users do not count.
    const User all{.name = "", .home = "/", .can_read = {"/"}, .can_write = {}};
    const auto place = find_place(computer.root, all, "/", computer.log_folder);
    return place && std::ranges::any_of(place->folder->files, [address](const File& log) {
               const auto* const text = std::get_if<std::string>(&log.content);
               return text != nullptr && shows_address(*text, address);
           });
}

} // namespace

std::string Simulation::job_text(Key key) const {
    std::vector<Texts::Value> addresses{
        {.place = mission_.laptop.name, .text = mission_.laptop.address},
    };
    for (const Computer& computer : mission_.others) {
        addresses.push_back({.place = computer.name, .text = computer.address});
    }
    return texts_.get(key, addresses);
}

bool Simulation::is_true(const Goal& goal) const {
    if (const auto* const file = std::get_if<FileInLoot>(&goal.condition)) {
        return is_in_loot(mission_.laptop, file->name);
    }
    if (const auto* const log = std::get_if<NoLogLeft>(&goal.condition)) {
        return std::ranges::none_of(mission_.others, [this, log](const Computer& computer) {
            return computer.address == log->address &&
                   has_log_of(computer, mission_.laptop.address);
        });
    }
    return !connection_;
}

void Simulation::mark_goals() {
    if (!mission_.job) {
        return;
    }
    bool done = true;
    for (std::size_t index = 0; index < job_.goals.size(); ++index) {
        done = done && is_true(mission_.job->goals[index]);
        job_.goals[index].done = done;
    }
}

void Simulation::end_when_complete() {
    if (ending_ || job_.goals.empty() || !job_.goals.back().done) {
        return;
    }
    ending_ = Complete{
        .time_used = std::chrono::floor<std::chrono::seconds>(time_),
        .trace_started = std::ranges::any_of(
            traces_, [](const Trace& trace) { return trace.cause.has_value(); }),
    };
}

} // namespace no_route_home::sim

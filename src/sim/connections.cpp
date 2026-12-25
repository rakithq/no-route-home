// The commands that go to other computers: scan, connect, disconnect and get.
#include "sim/files.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/parse.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace no_route_home::sim {

namespace {

// The user of each visitor without a login.
constexpr std::string_view guest = "guest";

// A copy has one unit of work for each kilobyte, and at least this number.
constexpr std::uint64_t smallest_copy = 100;

std::uint64_t kilobytes_of(const File& file) {
    if (const auto* const size = std::get_if<Kilobytes>(&file.content)) {
        return size->count;
    }
    constexpr std::uint64_t bytes_of_kilobyte = 1000;
    return (std::get<std::string>(file.content).size() + bytes_of_kilobyte - 1) / bytes_of_kilobyte;
}

// Null when no service waits on the port.
const Service* find_service(const Computer& computer, std::uint16_t port) {
    const auto found = std::ranges::find(computer.services, port, &Service::port);
    return found == computer.services.end() ? nullptr : &*found;
}

} // namespace

Simulation::Result<Simulation::SlowWork> Simulation::scan(const Call& call) {
    const Computer* const computer = find_computer(call.values.front());
    const bool counted = computer != nullptr && make_noise(*computer);
    return SlowWork{
        .units = mission_.work.scan,
        .finish = [address = call.values.front()](
                      Simulation& game) { return game.list_services(address); },
        .noisy_for = counted ? nullptr : computer,
    };
}

Simulation::Result<Simulation::Lines> Simulation::list_services(std::string_view address) {
    const Computer* const computer = find_computer(address);
    if (computer == nullptr) {
        return std::unexpected(net_message(Key{"net.no_computer"}, "scan", address));
    }
    if (computer->services.empty()) {
        std::string message =
            texts_.get(Key{"scan.no_ports"}, {{.place = "address", .text = address}});
        return Lines{line_of(std::move(message))};
    }
    struct Row {
        std::string port;
        std::string service;
        std::string version;
        Part way_in;
    };
    std::vector<Row> rows;
    rows.push_back({
        .port = texts_.get(Key{"scan.port"}),
        .service = texts_.get(Key{"scan.service"}),
        .version = texts_.get(Key{"scan.version"}),
        .way_in = {.text = texts_.get(Key{"scan.way_in"}), .style = Style::dim},
    });
    for (const Service& service : computer->services) {
        rows.push_back({
            .port = std::to_string(service.port),
            .service = service.name,
            .version = service.version,
            .way_in = way_in(service.access),
        });
    }
    const auto width = [&rows](std::string Row::* column) {
        std::size_t longest = 0;
        for (const Row& row : rows) {
            longest = std::max(longest, (row.*column).size());
        }
        return longest;
    };
    const std::size_t port = width(&Row::port);
    const std::size_t service = width(&Row::service);
    const std::size_t version = width(&Row::version);
    Lines lines;
    for (Row& row : rows) {
        lines.push_back({
            {
                .text = std::format("{:<{}}   {:<{}}   {:<{}}   ", row.port, port, row.service,
                                    service, row.version, version),
                .style = lines.empty() ? Style::dim : Style::normal,
            },
            std::move(row.way_in),
        });
    }
    return lines;
}

Simulation::Result<Simulation::SlowWork> Simulation::connect(const Call& call) {
    Result<ConnectWords> words = read_connect_words(call);
    if (!words) {
        return std::unexpected(std::move(words.error()));
    }
    if (connection_) {
        return std::unexpected(
            net_message(Key{"connect.open_already"}, "connect", connection_->computer->address));
    }
    // A wrong login is noisy from its start, and the player sees the answer at its end.
    if (const Computer* const computer = find_computer(words->address); computer != nullptr) {
        const Service* const service = find_service(*computer, words->port);
        if (service != nullptr &&
            let_in(*computer, *service, *words) == std::unexpected(Refusal::wrong_login)) {
            make_noise(*computer);
        }
    }
    return SlowWork{
        .units = mission_.work.connect,
        .finish = [words =
                       std::move(*words)](Simulation& game) { return game.open_connection(words); },
    };
}

Simulation::Result<Simulation::ConnectWords>
Simulation::read_connect_words(const Call& call) const {
    ConnectWords words;
    // The address and the port.
    std::vector<std::string_view> places;
    for (std::size_t index = 0; index < call.values.size(); ++index) {
        const std::string& word = call.values[index];
        if (word == "-u" || word == "-p") {
            std::optional<std::string>& value = word == "-u" ? words.user : words.password;
            if (value) {
                return std::unexpected(extra_word(*call.command, word));
            }
            ++index;
            if (index == call.values.size()) {
                return std::unexpected(missing_word(*call.command));
            }
            value = call.values[index];
        } else if (places.size() < 2) {
            places.push_back(word);
        } else {
            return std::unexpected(extra_word(*call.command, word));
        }
    }
    if (places.size() < 2) {
        return std::unexpected(missing_word(*call.command));
    }
    words.address = places[0];
    const std::optional<std::uint32_t> port = read_number(places[1]);
    if (!port || *port > std::numeric_limits<std::uint16_t>::max()) {
        return std::unexpected(
            texts_.get(Key{"connect.not_a_port"}, {
                                                      {.place = "command", .text = "connect"},
                                                      {.place = "port", .text = places[1]},
                                                  }));
    }
    words.port = static_cast<std::uint16_t>(*port);
    return words;
}

Simulation::Result<Simulation::Lines> Simulation::open_connection(const ConnectWords& words) {
    Computer* const computer = find_computer(words.address);
    if (computer == nullptr) {
        return std::unexpected(net_message(Key{"net.no_computer"}, "connect", words.address));
    }
    const Service* const service = find_service(*computer, words.port);
    if (service == nullptr) {
        return std::unexpected(texts_.get(Key{"connect.no_port"},
                                          {
                                              {.place = "command", .text = "connect"},
                                              {.place = "address", .text = words.address},
                                              {.place = "port", .text = std::to_string(words.port)},
                                          }));
    }
    const std::expected<Entry, Refusal> entry = let_in(*computer, *service, words);
    if (!entry) {
        const Key key = entry.error() == Refusal::login_needed ? Key{"connect.login_needed"}
                                                               : Key{"connect.wrong_login"};
        return std::unexpected(texts_.get(key, {{.place = "command", .text = "connect"}}));
    }
    const User& user = *entry->user;
    connection_ = Connection{.computer = computer, .user = &user, .folder = user.home};
    last_computer_ = computer;
    write_log(*computer, user);
    // This line comes before the one about a trace that starts now. No command reads the
    // output of a connect.
    new_lines_.push_back(
        line_of(texts_.get(Key{"connect.done"}, {
                                                    {.place = "user", .text = user.name},
                                                    {.place = "address", .text = words.address},
                                                })));
    if (entry->noisy) {
        make_noise(*computer);
    }
    for (Task& task : tasks_) {
        if (task.slow_work.noisy_for == computer) {
            make_noise(*computer);
            task.slow_work.noisy_for = nullptr;
        }
    }
    return {};
}

std::expected<Simulation::Entry, Simulation::Refusal>
Simulation::let_in(const Computer& computer, const Service& service, const ConnectWords& words) {
    const bool by_weakness = service.access == Access::weak && words.user == guest;
    const bool as_guest = service.access == Access::open || by_weakness;
    if (!as_guest && (!words.user || !words.password)) {
        return std::unexpected(Refusal::login_needed);
    }
    const std::string_view name = as_guest ? guest : std::string_view(*words.user);
    const auto user = std::ranges::find(computer.users, name, &User::name);
    if (user == computer.users.end() || (!as_guest && user->password != words.password)) {
        return std::unexpected(Refusal::wrong_login);
    }
    return Entry{.user = &*user, .noisy = by_weakness};
}

void Simulation::write_log(Computer& computer, const User& user) const {
    std::vector<File>& logs = make_folder(computer.root, computer.log_folder).files;
    const std::string start = std::format("{:%m%d-%H%M%S}", now());
    std::string name = start + ".log";
    for (int number = 2; std::ranges::contains(logs, name, &File::name); ++number) {
        name = std::format("{}-{}.log", start, number);
    }
    logs.push_back({
        .name = std::move(name),
        .content = texts_.get(Key{"connect.log"},
                              {
                                  {.place = "time", .text = std::format("{:%F %T}", now())},
                                  {.place = "user", .text = user.name},
                                  {.place = "address", .text = mission_.laptop.address},
                              }),
    });
}

Simulation::Result<Simulation::Lines> Simulation::disconnect(const Call& /*call*/,
                                                             const Lines& /*input*/) {
    if (!connection_) {
        return std::unexpected(
            texts_.get(Key{"net.no_connection"}, {{.place = "command", .text = "disconnect"}}));
    }
    Lines lines;
    for (const Task& task : tasks_) {
        if (needs_connection(task)) {
            lines.push_back(task_line(Key{"task.stopped_too"}, task));
        }
    }
    std::erase_if(tasks_, needs_connection);
    lines.push_back(line_of(texts_.get(
        Key{"disconnect.done"}, {{.place = "address", .text = connection_->computer->address}})));
    connection_.reset();
    return lines;
}

Simulation::Result<Simulation::SlowWork> Simulation::get(const Call& call) {
    if (!connection_) {
        return std::unexpected(
            texts_.get(Key{"net.no_connection"}, {{.place = "command", .text = "get"}}));
    }
    const Result<Place> place = find_file(call, call.values.front());
    if (!place) {
        return std::unexpected(place.error());
    }
    // The copy is of the file as it is now.
    return SlowWork{
        .units = std::max(smallest_copy, kilobytes_of(*place->file)),
        .finish = [file = *place->file](Simulation& game) { return game.save_loot(file); },
    };
}

Simulation::Result<Simulation::Lines> Simulation::save_loot(const File& file) {
    const std::string folder =
        std::format("{}/{}", mission_.laptop.users.front().home, loot_folder);
    std::vector<File>& loot = make_folder(mission_.laptop.root, folder).files;
    std::erase_if(loot, [&file](const File& old) { return old.name == file.name; });
    loot.push_back(file);
    return Lines{line_of(texts_.get(Key{"get.done"}, {{.place = "file", .text = file.name}}))};
}

std::string Simulation::net_message(Key key, std::string_view command,
                                    std::string_view address) const {
    return texts_.get(
        key, {{.place = "command", .text = command}, {.place = "address", .text = address}});
}

Part Simulation::way_in(Access access) const {
    switch (access) {
    case Access::open:
        return {.text = texts_.get(Key{"scan.open"}), .style = Style::normal};
    case Access::login:
        return {.text = texts_.get(Key{"scan.login"}), .style = Style::dim};
    case Access::weak:
        return {
            .text = texts_.get(Key{"scan.weak"}, {{.place = "user", .text = guest}}),
            .style = Style::warning,
        };
    }
    return {};
}

Computer* Simulation::find_computer(std::string_view address) {
    if (address == mission_.laptop.address) {
        return &mission_.laptop;
    }
    const auto found = std::ranges::find(mission_.others, address, &Computer::address);
    return found == mission_.others.end() ? nullptr : &*found;
}

} // namespace no_route_home::sim

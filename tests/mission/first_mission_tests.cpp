#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "test_texts.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <format>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using namespace no_route_home;
using namespace std::chrono_literals;

namespace {

// More time than a command of the examples needs.
constexpr std::chrono::seconds slow{10};

constexpr std::string_view noisy_way = "connect 203.0.113.41 21 -u guest";
constexpr std::string_view quiet_way = "connect 203.0.113.41 2210 -u trainee -p watermark";

bool is_warning(const sim::Line& line) {
    return line.front().style == sim::Style::warning;
}

std::string text_of(const sim::Line& line) {
    std::string text;
    for (const sim::Part& part : line) {
        text += part.text;
    }
    return text;
}

// A person who plays the mission. They need this time for each character, and for Enter. The
// game goes on while they type. After a slow command, they wait for the prompt.
class Player {
  public:
    explicit Player(std::chrono::milliseconds time_for_character)
        : time_for_character_(time_for_character) {}

    // Types the line, and gives the output that comes until the prompt is back.
    std::vector<std::string> type(std::string_view line) {
        game_.advance(time_for_character_ * (std::ssize(line) + 1));
        // The output of a task in the background can come before the line.
        static_cast<void>(read());
        game_.run(line);
        std::vector<std::string> output = read();
        while (!last_.progress.empty()) {
            pass(100ms);
            std::ranges::copy(read(), std::back_inserter(output));
        }
        // Nothing runs after the end of the mission.
        CHECK(!output.empty());
        return output.empty() ? std::vector{std::string()} : output;
    }

    // Deletes the logs of this mission. It starts at 23:40, so the name of a log shows that it
    // is not an old one.
    void delete_own_logs() {
        type("cd /log");
        const std::string names = type("ls").back();
        for (const auto part : std::views::split(names, std::string_view("   "))) {
            const std::string_view name(part);
            if (name.starts_with("0303-23")) {
                // Only the typed line.
                CHECK(type("rm " + std::string(name)).size() == 1);
            }
        }
    }

    // Looks at the screen until the copy in the background is complete. The command wait stops
    // when the trace is near, so it is not enough.
    void look_at_copy() {
        while (last_.ending == std::nullopt && !goals().starts_with('x')) {
            pass(100ms);
        }
    }

    void pass(std::chrono::milliseconds time) { game_.advance(time); }

    // The marks of the goals, for example "xx-".
    [[nodiscard]] std::string goals() {
        static_cast<void>(read());
        std::string marks;
        for (const sim::GoalReading& goal : last_.job.goals) {
            marks += goal.done ? 'x' : '-';
        }
        return marks;
    }

    [[nodiscard]] std::optional<sim::Ending> ending() {
        static_cast<void>(read());
        return last_.ending;
    }

    // How the mission ended, for example "complete, no trace".
    [[nodiscard]] std::string_view end() {
        const std::optional<sim::Ending> end = ending();
        if (!end) {
            return "no end";
        }
        if (const auto* const complete = std::get_if<sim::Complete>(&*end)) {
            return complete->trace_started ? "complete, a trace" : "complete, no trace";
        }
        return "found";
    }

    [[nodiscard]] std::string prompt() {
        static_cast<void>(read());
        return text_of(last_.prompt);
    }

    [[nodiscard]] const std::vector<std::string>& problems() const { return problems_; }

  private:
    std::vector<std::string> read() {
        last_ = game_.read();
        std::vector<std::string> lines;
        std::ranges::transform(last_.new_lines, std::back_inserter(lines), text_of);
        return lines;
    }

    std::vector<std::string> problems_;
    sim::Simulation game_{mission::first_mission(), test::real_texts(problems_)};
    sim::Reading last_{game_.read()};
    std::chrono::milliseconds time_for_character_;
};

// Two characters in each second: about 24 words in each minute, which is slow.
constexpr std::chrono::milliseconds slow_typing{500};
// Five characters in each second.
constexpr std::chrono::milliseconds usual_typing{200};

// Finds the login on the web server, as a player who knows nothing. Gives the line with it.
std::string find_login(Player& player) {
    player.type("help");
    player.type("scan 203.0.113.41");
    player.type("scan 203.0.113.40");
    player.type("connect 203.0.113.40 80");
    player.type("ls");
    player.type("cat readme.txt");
    player.type("ls old");
    const std::string login = player.type("cat old/new-staff.txt").back();
    player.type("disconnect");
    return login;
}

// The texts of all files in the folder.
// NOLINTNEXTLINE(misc-no-recursion): a folder has folders.
std::vector<std::string> texts_in(const sim::Folder& folder) {
    std::vector<std::string> texts;
    for (const sim::File& file : folder.files) {
        if (const auto* const text = std::get_if<std::string>(&file.content)) {
            texts.push_back(*text);
        }
    }
    for (const sim::Folder& inner : folder.folders) {
        std::ranges::move(texts_in(inner), std::back_inserter(texts));
    }
    return texts;
}

// All words of the text that look like an address.
std::vector<std::string> addresses_in(std::string_view text) {
    constexpr std::string_view signs = "0123456789.";
    std::vector<std::string> addresses;
    while (!text.empty()) {
        const std::size_t start = std::min(text.find_first_of(signs), text.size());
        text.remove_prefix(start);
        const std::size_t size = std::min(text.find_first_not_of(signs), text.size());
        std::string_view word = text.substr(0, size);
        text.remove_prefix(size);
        while (word.ends_with('.')) {
            word.remove_suffix(1);
        }
        if (std::ranges::count(word, '.') == 3) {
            addresses.emplace_back(word);
        }
    }
    return addresses;
}

// The names of the logs on the connected computer.
std::vector<std::string> logs_of(sim::Simulation& game) {
    static_cast<void>(game.read());
    game.run("ls /log | grep log");
    std::vector<std::string> logs;
    // Without the typed line.
    for (const sim::Line& row : game.read().new_lines | std::views::drop(1)) {
        logs.push_back(text_of(row));
    }
    return logs;
}

// "2005-03-03 23:40:02 login of guest from ..." is in the file 0303-234002.log.
std::string log_name_of(std::string_view text) {
    return std::format("{}{}-{}{}{}.log", text.substr(5, 2), text.substr(8, 2), text.substr(11, 2),
                       text.substr(14, 2), text.substr(17, 2));
}

// Two of the commands work only during a connection, and one needs two tasks.
void prepare_for(std::string_view command, sim::Simulation& game) {
    if (command == "first") {
        game.run("scan 203.0.113.40 &");
        game.run("scan 203.0.113.40 &");
        CHECK(game.read().new_lines.size() == 5);
    }
    if (command == "get" || command == "disconnect") {
        game.run("connect 203.0.113.40 80");
        game.advance(slow);
        CHECK(game.read().prompt.front().text.contains("@marrowby-web:"));
    }
}

} // namespace

TEST_CASE("the first mission starts on the laptop, and its first line names help") {
    std::vector<std::string> problems;
    sim::Simulation game(mission::first_mission(), test::real_texts(problems));
    game.run("ls");
    const sim::Reading reading = game.read();
    REQUIRE(reading.prompt.size() == 1);
    CHECK(reading.prompt.front().text == "wren@laptop:~$ ");
    REQUIRE(reading.new_lines.size() == 3);
    CHECK(text_of(reading.new_lines[0]) == "To see all commands, type help");
    CHECK(reading.new_lines[2].front().text == "loot/   music/   notes.txt");
    CHECK(!reading.ending);
    CHECK(problems.empty());
}

TEST_CASE("the job gives the addresses, but not the ports, the note and the password") {
    std::vector<std::string> problems;
    sim::Simulation game(mission::first_mission(), test::real_texts(problems));
    const sim::JobReading job = game.read().job;
    CHECK(job.title.contains("Marrowby Paper"));
    CHECK(addresses_in(job.text).size() == 3);
    for (const std::string_view address : {"203.0.113.40", "203.0.113.41", "198.51.100.7"}) {
        CHECK(job.text.contains(address));
    }
    for (const std::string_view secret : {"2210", "21 ", "80", "staff", "trainee", "watermark"}) {
        CHECK(!job.text.contains(secret));
    }
    REQUIRE(job.goals.size() == 3);
    CHECK(job.goals[0].text.contains("prices-2005.dat"));
    CHECK(job.goals[1].text.contains("203.0.113.41"));
    CHECK(problems.empty());
}

TEST_CASE("the noisy way completes the mission, also for a player who does not know the files") {
    Player player(usual_typing);
    player.type("scan 203.0.113.41");
    player.type(noisy_way);
    CHECK(player.prompt() == "guest@marrowby-files:~$ ");
    player.type("ls");
    player.type("ls sales");
    player.type("get sales/prices-2005.dat &");
    CHECK(player.goals() == "---");
    // The copy needs 40 of the 60 seconds, so the player deletes the log during it.
    player.delete_own_logs();
    player.look_at_copy();
    CHECK(player.goals() == "xx-");
    player.type("disconnect");
    CHECK(player.goals() == "xxx");
    CHECK(player.end() == "complete, a trace");
    CHECK(player.problems().empty());
}

TEST_CASE("the noisy way is also possible for a slow person who knows the place of the file") {
    Player player(slow_typing);
    player.type(noisy_way);
    player.type("get sales/prices-2005.dat &");
    player.delete_own_logs();
    player.look_at_copy();
    player.type("disconnect");
    CHECK(player.end() == "complete, a trace");
}

TEST_CASE("the quiet way completes the mission, also for a player who does not know the files") {
    Player player(usual_typing);
    CHECK(find_login(player).ends_with("user trainee, password watermark"));
    player.type(quiet_way);
    CHECK(player.prompt() == "trainee@marrowby-files:~$ ");
    player.type("ls");
    player.type("cat first-week.txt");
    player.type("ls /shared/sales");
    player.delete_own_logs();
    player.type("get /shared/sales/prices-2005.dat");
    CHECK(player.goals() == "xx-");
    player.type("disconnect");
    CHECK(player.end() == "complete, a trace");
    CHECK(player.problems().empty());
}

TEST_CASE("a fast player who knows the login can leave before a trace starts") {
    Player player(20ms);
    player.type(quiet_way);
    player.type("get /shared/sales/prices-2005.dat &");
    player.delete_own_logs();
    player.look_at_copy();
    player.type("disconnect");
    CHECK(player.end() == "complete, no trace");
}

TEST_CASE("the quiet way is long enough for a slow person who does not know the files") {
    Player player(slow_typing);
    find_login(player);
    player.type(quiet_way);
    player.type("ls");
    player.type("cat first-week.txt");
    player.type("ls /shared/sales");
    player.type("get /shared/sales/prices-2005.dat &");
    player.delete_own_logs();
    player.look_at_copy();
    CHECK(player.goals() == "xx-");
    player.type("disconnect");
    CHECK(player.end() == "complete, a trace");
}

TEST_CASE("a player who stays too long loses") {
    Player player(slow_typing);
    player.type(noisy_way);
    player.type("ls");
    player.type("cat readme.txt");
    player.type("ls sales");
    player.type("get sales/prices-2005.dat");
    const std::optional<sim::Ending> end = player.ending();
    REQUIRE(end);
    REQUIRE(std::holds_alternative<sim::Found>(*end));
    const auto& found = std::get<sim::Found>(*end);
    CHECK(found.cause == sim::TraceCause::noise);
    CHECK(found.more_noise == 0);
    CHECK(found.open_goal == "Get prices-2005.dat");
}

TEST_CASE("a player who leaves with a log behind connects again, deletes both logs and wins") {
    Player player(slow_typing);
    player.type(quiet_way);
    player.type("get /shared/sales/prices-2005.dat");
    player.type("disconnect");
    CHECK(player.goals() == "x--");
    CHECK(!player.ending());
    // The trace goes on from the same point, and this connection writes one more log.
    player.type(quiet_way);
    CHECK(player.goals() == "x--");
    player.delete_own_logs();
    CHECK(player.goals() == "xx-");
    player.type("disconnect");
    CHECK(player.end() == "complete, a trace");
}

TEST_CASE("no user can delete the target file or the note with the password") {
    struct Visit {
        std::string_view connect;
        std::string_view file;
    };
    for (const auto& [connect, file] : {
             Visit{.connect = noisy_way, .file = "/shared/sales/prices-2005.dat"},
             Visit{.connect = quiet_way, .file = "/shared/sales/prices-2005.dat"},
             Visit{.connect = "connect 203.0.113.40 80", .file = "/site/old/new-staff.txt"},
         }) {
        std::vector<std::string> problems;
        sim::Simulation game(mission::first_mission(), test::real_texts(problems));
        game.run(connect);
        game.advance(slow);
        const std::size_t name = file.rfind('/') + 1;
        game.run(std::format("rm {}", file));
        static_cast<void>(game.read());
        game.run(std::format("ls {} | grep {}", file.substr(0, name), file.substr(name)));
        CHECK(game.read().new_lines.size() == 2);
        CHECK(problems.empty());
    }
}

TEST_CASE("the player can delete their copy, and then get the file again") {
    Player player(usual_typing);
    player.type(quiet_way);
    player.type("get /shared/sales/prices-2005.dat");
    player.type("disconnect");
    CHECK(player.goals() == "x--");
    player.type("rm loot/prices-2005.dat");
    CHECK(player.goals() == "---");
    player.type(quiet_way);
    player.type("get /shared/sales/prices-2005.dat");
    CHECK(player.goals() == "x--");
}

TEST_CASE("the old logs look like the ones that the game writes") {
    std::vector<std::string> problems;
    sim::Simulation game(mission::first_mission(), test::real_texts(problems));
    for (const std::string_view line : {std::string_view("connect 203.0.113.40 80"), noisy_way}) {
        game.run(line);
        game.advance(2s);
        const std::vector<std::string> logs = logs_of(game);
        REQUIRE(logs.size() == 3);
        for (const std::string& log : logs) {
            game.run("cat /log/" + log);
            const std::string text = text_of(game.read().new_lines.back());
            CHECK(log_name_of(text) == log);
            CHECK(text.contains(" login of "));
            CHECK(text.contains(" from "));
            // Only the newest one shows the player.
            CHECK(text.contains("198.51.100.7") == (log == logs.back()));
        }
        game.run("disconnect");
    }
    CHECK(problems.empty());
}

// RFC 5737 reserves these ranges for documentation, so no real computer has one
// of these addresses.
TEST_CASE("no address in the mission and in the texts is the address of a real computer") {
    constexpr std::array<std::string_view, 3> reserved{"192.0.2.", "198.51.100.", "203.0.113."};
    const sim::Mission mission = mission::first_mission();
    std::vector<std::string> computers{mission.laptop.address};
    std::vector<std::string> texts = texts_in(mission.laptop.root);
    texts.push_back(test::read_file(NO_ROUTE_HOME_ASSETS "text/en.txt"));
    for (const sim::Computer& computer : mission.others) {
        computers.push_back(computer.address);
        std::ranges::move(texts_in(computer.root), std::back_inserter(texts));
    }
    std::vector<std::string> addresses = computers;
    for (const std::string& text : texts) {
        std::ranges::move(addresses_in(text), std::back_inserter(addresses));
    }
    // Three computers, and four old logs.
    CHECK(addresses.size() >= 7);
    for (const std::string& address : addresses) {
        CHECK(std::ranges::any_of(reserved, [&address](std::string_view range) {
            return address.starts_with(range) && address.size() > range.size();
        }));
    }
    for (const std::string& address : computers) {
        CHECK(std::ranges::count(computers, address) == 1);
    }
}

TEST_CASE("the example of each command in the help works at the start of the first mission") {
    std::vector<std::string> problems;
    sim::Simulation list(mission::first_mission(), test::real_texts(problems));
    list.run("help");
    const std::vector<sim::Line> commands = list.read().new_lines;
    REQUIRE(commands.size() > 3);
    // Without the first line, the typed line and the last line, which is not about one command.
    for (const sim::Line& row : std::span(commands).subspan(2, commands.size() - 3)) {
        const std::string& padded = row.front().text;
        const std::string command = padded.substr(0, padded.find(' '));
        sim::Simulation game(mission::first_mission(), test::real_texts(problems));
        prepare_for(command, game);
        static_cast<void>(game.read());
        game.run("help " + command);
        const std::vector<sim::Line> help = game.read().new_lines;
        // One more line for a noisy command.
        const bool noisy = command == "scan" || command == "connect";
        REQUIRE(help.size() == (noisy ? 6 : 5));
        const std::string example = help.back().back().text;
        CHECK(example.contains(command));
        game.run(example);
        game.advance(slow);
        const sim::Reading reading = game.read();
        CHECK(std::ranges::none_of(reading.new_lines, is_warning));
        // These three have no output.
        const bool silent = command == "cd" || command == "rm" || command == "clear";
        CHECK((reading.new_lines.size() < 2) == silent);
    }
    CHECK(problems.empty());
}

TEST_CASE("the player can read all files of the laptop, and can delete only their own") {
    std::vector<std::string> problems;
    sim::Simulation game(mission::first_mission(), test::real_texts(problems));
    static_cast<void>(game.read());
    game.run("cat /system/version.txt");
    game.run("rm /system/version.txt");
    game.run("cat /system/version.txt");
    const std::vector<sim::Line> lines = game.read().new_lines;
    REQUIRE(lines.size() == 6);
    CHECK(lines[1].front().style == sim::Style::normal);
    CHECK(lines[3].front().style == sim::Style::warning);
    CHECK(lines[5] == lines[1]);
    CHECK(problems.empty());
}

// The slow commands and the connection: scan, connect, get and disconnect.
#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "test_game.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <format>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace no_route_home::sim;
using namespace no_route_home::test;
using namespace std::chrono_literals;

namespace {

// The laptop has the address 192.0.2.1. On the depot, guest can read /pub and the
// logs, and mia can also delete the logs.
Mission mission_with_depot() {
    Mission mission = small_mission();
    mission.laptop.root.folders[0].folders[0].folders.push_back(
        {.name = "loot", .folders = {}, .files = {}});
    const Folder pub{
        .name = "pub",
        .folders = {{.name = "old", .folders = {}, .files = {}}},
        .files =
            {
                {.name = "list.txt", .content = "nails\nrope\n"},
                {.name = "photo.dat", .content = Kilobytes{250}},
            },
    };
    const Folder mia{
        .name = "mia",
        .folders = {},
        .files = {{.name = "letter.txt", .content = "hello\n"}},
    };
    mission.others.push_back({
        .name = "depot",
        .address = "192.0.2.20",
        .root =
            {
                .name = "",
                .folders =
                    {
                        pub,
                        {.name = "home", .folders = {mia}, .files = {}},
                        {.name = "log", .folders = {}, .files = {}},
                    },
                .files = {},
            },
        .users =
            {
                {
                    .name = "guest",
                    .home = "/pub",
                    .can_read = {"/pub", "/log"},
                    .can_write = {},
                },
                {
                    .name = "mia",
                    .home = "/home/mia",
                    .can_read = {"/"},
                    .can_write = {"/home/mia", "/log"},
                    .password = "tin roof",
                },
            },
        .services =
            {
                {.port = 80, .name = "leaflet", .version = "1.0", .access = Access::open},
                {.port = 21, .name = "ferry", .version = "2.1", .access = Access::weak},
                {.port = 2210, .name = "bolt", .version = "4", .access = Access::login},
            },
        .log_folder = "/log",
    });
    mission.others.push_back({
        .name = "shed",
        .address = "192.0.2.30",
        .root = {.name = "", .folders = {}, .files = {}},
        .users = {},
        .services = {},
    });
    // 3 March 2005, 23:40.
    mission.start = std::chrono::local_days{std::chrono::year{2005} / 3 / 3} + 23h + 40min;
    return mission;
}

Simulation start_with_depot() {
    return start(mission_with_depot());
}

// The output of a slow command after this time, without the line itself.
std::string slow_answer(Simulation& game, std::string_view line, std::chrono::milliseconds time) {
    game.run(line);
    game.advance(time);
    const std::vector<Line> lines = game.read().new_lines;
    return lines.empty() ? "no line" : show(std::span(lines).subspan(1));
}

constexpr std::string_view depot_ports = "d[PORT   SERVICE   VERSION   ]d[WAY IN]/"
                                         "n[80     leaflet   1.0       ]n[open]/"
                                         "n[21     ferry     2.1       ]w[weak guest]/"
                                         "n[2210   bolt      4         ]d[login]/";

} // namespace

TEST_CASE("scan needs 8 seconds, and then shows the ports with service, version and way in") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "scan 192.0.2.20", 7990ms).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == depot_ports);
}

TEST_CASE("a slow command shows its progress, and the prompt is back after it") {
    Simulation game = start_with_depot();
    CHECK(game.read().progress.empty());
    game.run("scan 192.0.2.20");
    Reading reading = game.read();
    CHECK(reading.prompt.empty());
    CHECK(show(reading.progress) == "n[[........................................] ]d[0 %, 8.0 s]");
    game.advance(2010ms);
    reading = game.read();
    CHECK(reading.prompt.empty());
    CHECK(show(reading.progress) == "n[[##########..............................] ]d[25 %, 6.0 s]");
    game.advance(5980ms);
    CHECK(show(game.read().progress) ==
          "n[[#######################################.] ]d[99 %, 0.1 s]");
    game.advance(10ms);
    reading = game.read();
    CHECK(reading.progress.empty());
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
}

TEST_CASE("a line has no effect while a slow command runs") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "scan 192.0.2.20", 1s).empty());
    game.run("cd music");
    game.run("scan 192.0.2.30");
    CHECK(new_lines(game).empty());
    game.advance(7s);
    CHECK(new_lines(game) == depot_ports);
    CHECK(show(game.read().prompt) == "p[ann@box:~$ ]");
}

TEST_CASE("Ctrl+C stops the slow command, and the prompt is back immediately") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "scan 192.0.2.20", 7990ms).empty());
    game.stop();
    const Reading reading = game.read();
    CHECK(show(reading.new_lines) == "d[scan stopped]/");
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
    CHECK(reading.progress.empty());
    game.advance(1min);
    CHECK(new_lines(game).empty());
}

TEST_CASE("Ctrl+C with no slow command does nothing") {
    Simulation game = start_with_depot();
    game.stop();
    CHECK(new_lines(game).empty());
}

TEST_CASE("scan of an address with no computer or no ports needs the same time") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "scan 192.0.2.99", 7990ms).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "w[scan: nobody at 192.0.2.99]/");
    CHECK(slow_answer(game, "scan 192.0.2.30", 8s) == "n[192.0.2.30 has no port]/");
    CHECK(slow_answer(game, "scan 192.0.2.1", 8s) == "n[192.0.2.1 has no port]/");
}

TEST_CASE("scan with missing or too many words gives a warning immediately") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "scan") == "w[scan needs more: scan.usage]/");
    CHECK(answer(game, "scan 192.0.2.20 21") == "w[scan does not use 21]/");
}

TEST_CASE("grep reads the output of scan when the scan finishes") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "scan 192.0.2.20 | grep 2 | grep fer", 7990ms).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "n[21     ferry     2.1       ]w[weak guest]/");
    CHECK(slow_answer(game, "scan 192.0.2.99 | grep nobody", 8s) ==
          "w[scan: nobody at 192.0.2.99]/");
}

TEST_CASE("connect to an open service needs 2 seconds and no login") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 1990ms).empty());
    game.advance(10ms);
    const Reading reading = game.read();
    CHECK(show(reading.new_lines) == "n[guest is on 192.0.2.20]/");
    CHECK(show(reading.prompt) == "p[guest@depot:~$ ]");
}

TEST_CASE("an open service takes each user as guest") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80 -u mia -p \"tin roof\"", 2s) ==
          "n[guest is on 192.0.2.20]/");
}

TEST_CASE("connect with the user and the password works where a login is necessary") {
    for (const std::string_view line : {
             "connect 192.0.2.20 2210 -u mia -p \"tin roof\"",
             "connect 192.0.2.20 2210 -p \"tin roof\" -u mia",
             "connect -u mia 192.0.2.20 -p \"tin roof\" 2210",
             // A weak service also takes a correct login.
             "connect 192.0.2.20 21 -u mia -p \"tin roof\"",
         }) {
        Simulation game = start_with_depot();
        CHECK(slow_answer(game, line, 2s) == "n[mia is on 192.0.2.20]/");
        CHECK(show(game.read().prompt) == "p[mia@depot:~$ ]");
    }
}

TEST_CASE("a weak service takes guest without a password") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 21 -u guest", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(show(game.read().prompt) == "p[guest@depot:~$ ]");
}

TEST_CASE("a wrong login gives a message, and it does not tell which word is wrong") {
    Simulation game = start_with_depot();
    for (const std::string_view line : {
             "connect 192.0.2.20 2210 -u mia -p tin",
             "connect 192.0.2.20 2210 -u nobody -p \"tin roof\"",
             "connect 192.0.2.20 2210 -u guest -p guest",
             "connect 192.0.2.20 21 -u mia -p \"\"",
         }) {
        CHECK(slow_answer(game, line, 1990ms).empty());
        game.advance(10ms);
        CHECK(new_lines(game) == "w[connect: wrong login]/");
        CHECK(show(game.read().prompt) == "p[ann@box:~$ ]");
    }
}

TEST_CASE("a service that needs a login asks for the missing words") {
    Simulation game = start_with_depot();
    for (const std::string_view line : {
             "connect 192.0.2.20 2210",
             "connect 192.0.2.20 2210 -u mia",
             "connect 192.0.2.20 2210 -p \"tin roof\"",
             "connect 192.0.2.20 2210 -u guest",
             "connect 192.0.2.20 21",
         }) {
        CHECK(slow_answer(game, line, 2s) == "w[connect: who?]/");
    }
}

TEST_CASE("connect to a wrong address or a wrong port needs the same time") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.99 80", 1990ms).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "w[connect: nobody at 192.0.2.99]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 81", 1990ms).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "w[connect: 192.0.2.20 has no 81]/");
    CHECK(slow_answer(game, "connect 192.0.2.1 80", 2s) == "w[connect: 192.0.2.1 has no 80]/");
}

TEST_CASE("connect with missing, wrong or too many words gives a warning immediately") {
    Simulation game = start_with_depot();
    const std::string more = "w[connect needs more: connect ADDRESS PORT]/";
    CHECK(answer(game, "connect") == more);
    CHECK(answer(game, "connect 192.0.2.20") == more);
    CHECK(answer(game, "connect 192.0.2.20 -u mia") == more);
    CHECK(answer(game, "connect 192.0.2.20 80 -u") == more);
    CHECK(answer(game, "connect 192.0.2.20 80 -u mia -p") == more);
    CHECK(answer(game, "connect 192.0.2.20 80 81") == "w[connect does not use 81]/");
    CHECK(answer(game, "connect 192.0.2.20 80 -x") == "w[connect does not use -x]/");
    CHECK(answer(game, "connect 192.0.2.20 80 -u mia -u ann") == "w[connect does not use -u]/");
    CHECK(answer(game, "connect 192.0.2.20 80 -p a -p b") == "w[connect does not use -p]/");
    // 65616 is 80 again when a part of the number is lost.
    for (const std::string port : {"web", "80x", "-80", "65616"}) {
        CHECK(answer(game, "connect 192.0.2.20 " + port) == "w[connect: " + port + " is no port]/");
    }
}

TEST_CASE("only one connection can be open at a time") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(answer(game, "connect 192.0.2.20 80") == "w[connect: leave 192.0.2.20]/");
    CHECK(show(game.read().prompt) == "p[guest@depot:~$ ]");
}

TEST_CASE("the file commands work on the connected computer, with the rights of the user") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(answer(game, "ls") == "n[list.txt   old/   photo.dat]/");
    CHECK(answer(game, "cat list.txt | grep rope") == "n[rope]/");
    CHECK(answer(game, "rm list.txt") == "w[rm: keep list.txt]/");
    CHECK(answer(game, "ls /home/mia") == "w[ls: do not read /home/mia]/");
    CHECK(prompt_after(game, "cd old") == "guest@depot:~/old$ ");
    CHECK(prompt_after(game, "cd /log") == "guest@depot:/log$ ");
    CHECK(prompt_after(game, "cd") == "guest@depot:~$ ");
}

TEST_CASE("scan works during a connection") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(slow_answer(game, "scan 192.0.2.20", 8s) == depot_ports);
}

TEST_CASE("each new connection writes one log with the time, the user and the laptop") {
    Simulation game = start_with_depot();
    game.advance(65s);
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(answer(game, "ls /log") == "n[0303-234107.log]/");
    CHECK(answer(game, "cat /log/0303-234107.log") ==
          "n[2005-03-03 23:41:07 guest from 192.0.2.1]/");
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 21 -u mia -p \"tin roof\"", 2s) ==
          "n[mia is on 192.0.2.20]/");
    CHECK(answer(game, "ls /log") == "n[0303-234107.log   0303-234109.log]/");
    CHECK(answer(game, "cat /log/0303-234109.log") == "n[2005-03-03 23:41:09 mia from 192.0.2.1]/");
    // Only mia can write there.
    CHECK(answer(game, "rm /log/0303-234107.log").empty());
    CHECK(answer(game, "ls /log") == "n[0303-234109.log]/");
}

TEST_CASE("two connections in the same second write two logs") {
    Mission mission = mission_with_depot();
    mission.work.connect = 10;
    Simulation game = start(std::move(mission));
    for (int count = 0; count < 3; ++count) {
        game.run("disconnect");
        game.run("connect 192.0.2.20 80");
        game.advance(100ms);
    }
    CHECK(new_lines(game).contains("guest is on"));
    CHECK(answer(game, "ls /log") == "n[0303-234000-2.log   0303-234000-3.log   0303-234000.log]/");
}

TEST_CASE("a scan, a wrong login, a stop and a disconnect write no log") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "scan 192.0.2.20", 8s) == depot_ports);
    CHECK(slow_answer(game, "connect 192.0.2.20 2210 -u mia -p x", 2s) ==
          "w[connect: wrong login]/");
    game.run("connect 192.0.2.20 80");
    game.advance(1s);
    game.stop();
    CHECK(new_lines(game).ends_with("d[connect stopped]/"));
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(answer(game, "ls /log") == "n[0303-234013.log   0303-234015.log]/");
}

TEST_CASE("disconnect needs no time, and the shell is back in the same folder of the laptop") {
    Simulation game = start_with_depot();
    game.run("cd music");
    CHECK(show(game.read().prompt) == "p[ann@box:~/music$ ]");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.run("cd old");
    CHECK(prompt_after(game, "disconnect") == "ann@box:~/music$ ");
    CHECK(answer(game, "ls") == "n[song.mp3]/");
}

TEST_CASE("disconnect without a connection or with one more word gives a warning") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "disconnect") == "w[disconnect: where?]/");
    CHECK(answer(game, "disconnect now") == "w[disconnect does not use now]/");
}

TEST_CASE("get puts the file in ~/loot only when the copy is complete") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    // One unit of work for each KB, and 100 units in each second.
    CHECK(slow_answer(game, "get photo.dat", 2490ms).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "n[got photo.dat]/");
    game.run("disconnect");
    CHECK(new_lines(game).ends_with("n[left 192.0.2.20]/"));
    CHECK(answer(game, "ls loot") == "n[photo.dat]/");
    CHECK(answer(game, "cat loot/photo.dat") == "w[cat: loot/photo.dat has 250 KB]/");
}

TEST_CASE("get of a small file needs one second, and the copy has its text") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.run("cd old");
    CHECK(new_lines(game).ends_with("c[cd old]/"));
    CHECK(slow_answer(game, "get ../list.txt", 990ms).empty());
    game.advance(10ms);
    // The name without the folders.
    CHECK(new_lines(game) == "n[got list.txt]/");
    game.run("disconnect");
    CHECK(new_lines(game).ends_with("n[left 192.0.2.20]/"));
    CHECK(answer(game, "cat loot/list.txt") == "n[nails]/n[rope]/");
}

TEST_CASE("a large text needs one unit of work for each KB that it starts") {
    Mission mission = mission_with_depot();
    mission.others[0].root.folders[0].files[0].content = std::string(150'001, 'x');
    Simulation game = start(std::move(mission));
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(slow_answer(game, "get list.txt", 1500ms).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "n[got list.txt]/");
}

TEST_CASE("a copy that Ctrl+C stops leaves nothing in ~/loot") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(slow_answer(game, "get photo.dat", 2490ms).empty());
    game.stop();
    CHECK(new_lines(game) == "d[get stopped]/");
    CHECK(show(game.read().prompt) == "p[guest@depot:~$ ]");
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    game.advance(1min);
    CHECK(answer(game, "ls loot").empty());
}

TEST_CASE("get replaces an older copy of the file") {
    Mission mission = mission_with_depot();
    mission.laptop.root.folders[0].folders[0].folders.back().files.push_back(
        {.name = "list.txt", .content = "old\n"});
    Simulation game = start(std::move(mission));
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(slow_answer(game, "get list.txt", 1s) == "n[got list.txt]/");
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(answer(game, "ls loot") == "n[list.txt]/");
    CHECK(answer(game, "cat loot/list.txt") == "n[nails]/n[rope]/");
}

TEST_CASE("get makes the folder ~/loot when it is not there") {
    Mission mission = mission_with_depot();
    mission.laptop.root.folders[0].folders[0].folders.pop_back();
    Simulation game = start(std::move(mission));
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(slow_answer(game, "get list.txt", 1s) == "n[got list.txt]/");
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(answer(game, "ls loot") == "n[list.txt]/");
}

TEST_CASE("get gives a warning immediately when it cannot copy") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "get todo.txt") == "w[get: where?]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(answer(game, "get") == "w[get needs more: get.usage]/");
    CHECK(answer(game, "get list.txt photo.dat") == "w[get does not use photo.dat]/");
    CHECK(answer(game, "get nope") == "w[get: no nope]/");
    CHECK(answer(game, "get old") == "w[get: old is a folder]/");
    CHECK(answer(game, "get /home/mia/letter.txt") == "w[get: do not read /home/mia/letter.txt]/");
}

TEST_CASE("connect and get cannot be before |, and scan can") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "connect 192.0.2.20 80 | grep x") == "w[connect cannot write into |]/");
    CHECK(answer(game, "get list.txt | grep x") == "w[get cannot write into |]/");
    CHECK(answer(game, "ls | scan 192.0.2.20") == "w[scan cannot read, grep can]/");
}

TEST_CASE("steps of 1, 16 and 250 ms give the same output and the same result") {
    struct Entry {
        std::string_view line;
        // The time until the next line. 250 and 16 do not divide all of them.
        std::chrono::milliseconds pause;
    };
    constexpr std::array entries{
        Entry{.line = "scan 192.0.2.20 | grep leaf", .pause = 8013ms},
        Entry{.line = "connect 192.0.2.20 21 -u guest", .pause = 1996ms},
        // This line comes one step too early, so it has no effect.
        Entry{.line = "cd old", .pause = 3ms},
        Entry{.line = "get photo.dat", .pause = 2507ms},
        Entry{.line = "disconnect", .pause = 5ms},
        Entry{.line = "connect 192.0.2.20 2210 -u mia -p \"tin roof\"", .pause = 2111ms},
        Entry{.line = "cat /log/0303-234010.log", .pause = 0ms},
        Entry{.line = "ls /log", .pause = 1ms},
        Entry{.line = "scan 192.0.2.30", .pause = 1234ms},
    };
    const auto play = [&entries](std::chrono::milliseconds longest) {
        Simulation game = start_with_depot();
        for (const Entry& entry : entries) {
            game.run(entry.line);
            for (std::chrono::milliseconds left = entry.pause; left > 0ms; left -= longest) {
                game.advance(std::min(left, longest));
            }
        }
        const Reading reading = game.read();
        return std::format("{}{}{}{:%F %T}", show(reading.new_lines), show(reading.prompt),
                           show(reading.progress), reading.now);
    };
    const std::string slowest = play(1ms);
    CHECK(slowest.contains("n[got photo.dat]/"));
    CHECK(slowest.contains("n[2005-03-03 23:40:10 guest from 192.0.2.1]/"));
    CHECK(slowest.contains("n[0303-234010.log   0303-234014.log]/"));
    CHECK(!slowest.contains("cd old"));
    CHECK(slowest.ends_with("s]2005-03-03 23:40:15"));
    CHECK(play(16ms) == slowest);
    CHECK(play(250ms) == slowest);
}

TEST_CASE("a game that moves to a different place keeps its connection and its slow command") {
    Simulation first = start_with_depot();
    CHECK(slow_answer(first, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    first.run("get list.txt");
    Simulation second = std::move(first);
    second.advance(1s);
    CHECK(new_lines(second).ends_with("n[got list.txt]/"));
    CHECK(answer(second, "ls") == "n[list.txt   old/   photo.dat]/");
    CHECK(answer(second, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(answer(second, "ls loot") == "n[list.txt]/");
}

TEST_CASE("10,000 random lines with slow commands do not stop the game") {
    const std::vector<std::string_view> pieces{
        "scan ",
        "connect ",
        "disconnect",
        "connect 192.0.2.20 80 ",
        "get ",
        "get list.txt ",
        "connect 192.0.2.20 21 -u guest ",
        "cat ",
        "rm ",
        "cd ",
        "192.0.2.20",
        "192.0.2.30 ",
        "21 ",
        "80 ",
        "2210 ",
        "-u ",
        "guest ",
        "mia ",
        "-p ",
        "\"tin roof\" ",
        "list.txt",
        "/log",
        " | grep ",
        "photo.dat",
    };
    // NOLINTNEXTLINE(bugprone-random-generator-seed): each run needs the same numbers.
    std::mt19937 random(2005);
    Simulation game = start_with_depot();
    std::size_t most_parts = 0;
    int connections = 0;
    int copies = 0;
    for (int count = 0; count < 10'000; ++count) {
        std::string line(pieces[random() % 10]);
        for (std::size_t left = random() % 5; left > 0; --left) {
            line += pieces[random() % pieces.size()];
        }
        game.run(line);
        game.advance(std::chrono::milliseconds{random() % 4000});
        if (random() % 8 == 0) {
            game.stop();
        }
        const Reading reading = game.read();
        // The shell always shows one of the two.
        CHECK(reading.prompt.empty() != reading.progress.empty());
        for (const Line& output : reading.new_lines) {
            most_parts = std::max(most_parts, output.size());
        }
        const std::string text = show(reading.new_lines);
        connections += text.contains(" is on ") ? 1 : 0;
        copies += text.contains("n[got ") ? 1 : 0;
    }
    CHECK(most_parts <= max_parts);
    CHECK(connections > 50);
    CHECK(copies > 10);
}

TEST_CASE("during a connection, Tab gives the names on the other computer") {
    Simulation game = start_with_depot();
    CHECK(tab(game, "cat li^") == "no name");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(tab(game, "cat li^") == "cat list.txt ^ [list.txt]");
    CHECK(tab(game, "get ^") == "get ^ [list.txt, old/, photo.dat]");
    CHECK(tab(game, "cat todo^") == "no name");
    // The guest cannot read the root folder and the home folder of mia.
    CHECK(tab(game, "ls /^") == "no name");
    CHECK(tab(game, "cat /home/^") == "no name");
    CHECK(tab(game, "cat /home/mia/^") == "no name");
    CHECK(tab(game, "cat ../home/mia/l^") == "no name");
    game.run("disconnect");
    CHECK(tab(game, "cat li^") == "no name");
    CHECK(tab(game, "cat todo^") == "cat todo.txt ^ [todo.txt]");
}

TEST_CASE("Tab works while a slow command runs, and changes nothing") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.20");
    static_cast<void>(game.read());
    CHECK(tab(game, "cat todo^") == "cat todo.txt ^ [todo.txt]");
    const Reading reading = game.read();
    CHECK(reading.new_lines.empty());
    CHECK(show(reading.progress) == "n[[........................................] ]d[0 %, 8.0 s]");
}

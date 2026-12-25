// Tasks in the background: &, tasks, first and wait.
#include "rakit_test.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "test_depot.hpp"
#include "test_game.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <string>
#include <string_view>

using namespace no_route_home::sim;
using namespace no_route_home::test;
using namespace std::chrono_literals;

TEST_CASE("with &, a slow command gets a number, and the prompt is back immediately") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.20 &");
    const Reading reading = game.read();
    CHECK(show(reading.new_lines) ==
          "p[ann@box:~$ ]c[scan 192.0.2.20 &]/d[1 started: scan 192.0.2.20]/");
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
    CHECK(reading.progress.empty());
}

TEST_CASE("the output of a task comes when it finishes, with its number") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "scan 192.0.2.20 &") == "d[1 started: scan 192.0.2.20]/");
    game.advance(7990ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "d[1 finished: scan 192.0.2.20]/" + std::string(depot_ports));
    game.advance(1min);
    CHECK(new_lines(game).empty());
}

TEST_CASE("& can have spaces around it, or none, and double quotes make it text") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "  scan 192.0.2.30&") == "d[1 started: scan 192.0.2.30]/");
    CHECK(answer(game, "scan \"192.0.2.30 &\"  &  ") == "d[2 started: scan \"192.0.2.30 &\"]/");
    CHECK(answer(game, "cat \"&\"") == "w[cat: no &]/");
}

TEST_CASE("& in a different place, or with no command, gives a warning, and nothing runs") {
    Simulation game = start_with_depot();
    for (const std::string_view line : {
             "cd music & ls",
             "cd music && ls",
             "cd music &&",
             "cd music & &",
             "cd music & | grep x",
             "cd music &x",
         }) {
        CHECK(answer(game, line) == "w[& is not at the end]/");
    }
    CHECK(answer(game, "&") == "w[empty command]/");
    CHECK(answer(game, "ls | &") == "w[empty command]/");
    CHECK(show(game.read().prompt) == "p[ann@box:~$ ]");
}

TEST_CASE("connect cannot run in the background") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "connect 192.0.2.20 80 &") == "w[connect needs the shell]/");
    game.advance(1min);
    const Reading reading = game.read();
    CHECK(reading.new_lines.empty());
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
}

TEST_CASE("& has no effect on a command that finishes immediately") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "cat todo.txt | grep car &") == "n[sell car]/");
    CHECK(prompt_after(game, "cd music &") == "ann@box:~/music$ ");
    // It also uses no number.
    CHECK(answer(game, "scan 192.0.2.30 &") == "d[1 started: scan 192.0.2.30]/");
}

TEST_CASE("a slow command that cannot start gets no number") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "get todo.txt &") == "w[get: where?]/");
    CHECK(answer(game, "scan &") == "w[scan needs more: scan.usage]/");
    CHECK(answer(game, "scan 192.0.2.30 &") == "d[1 started: scan 192.0.2.30]/");
}

TEST_CASE("a pipe also works in the background, and tells when no line is left") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "scan 192.0.2.20 | grep 80 &") ==
          "d[1 started: scan 192.0.2.20 | grep 80]/");
    game.advance(8s);
    CHECK(new_lines(game) == "d[1 finished: scan 192.0.2.20 | grep 80]/"
                             "n[80     leaflet   1.0       ]n[open]/");
    CHECK(answer(game, "scan 192.0.2.20 | grep x &") == "d[2 started: scan 192.0.2.20 | grep x]/");
    game.advance(8s);
    CHECK(new_lines(game) == "d[2 finished: scan 192.0.2.20 | grep x]/");
}

TEST_CASE("two tasks share the speed, and a task that finishes gives its part back") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.run("get photo.dat &");
    CHECK(new_lines(game).ends_with("d[1 started: get photo.dat]/"));
    CHECK(answer(game, "scan 192.0.2.30 &") == "d[2 started: scan 192.0.2.30]/");
    // 250 units with half of the speed.
    game.advance(4990ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "d[1 finished: get photo.dat]/n[got photo.dat]/");
    // The scan has 550 of its 800 units left, and now has the full speed.
    game.advance(5490ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "d[2 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/");
}

TEST_CASE("three equal tasks need three times the time, and finish in the order of their numbers") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.98 &");
    game.run("scan 192.0.2.99 &");
    static_cast<void>(game.read());
    game.advance(23990ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "d[1 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/"
                             "d[2 finished: scan 192.0.2.98]/w[scan: nobody at 192.0.2.98]/"
                             "d[3 finished: scan 192.0.2.99]/w[scan: nobody at 192.0.2.99]/");
}

TEST_CASE("tasks that finish in the same step keep the order of their numbers") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.98 &");
    game.run("scan 192.0.2.99 &");
    game.advance(10ms);
    // This one runs a little longer than the other three.
    game.run("scan 192.0.2.30 &");
    static_cast<void>(game.read());
    CHECK(answer(game, "wait")
              .starts_with("d[1 finished: scan 192.0.2.30]/"
                           "n[192.0.2.30 has no port]/"
                           "d[2 finished: scan 192.0.2.98]/"
                           "w[scan: nobody at 192.0.2.98]/"
                           "d[3 finished: scan 192.0.2.99]/"
                           "w[scan: nobody at 192.0.2.99]/d[waited "));
}

// 17 tasks cannot have exactly the same part.
TEST_CASE("the rest of a division goes to the task with the lowest number") {
    Simulation game = start_with_depot();
    for (int count = 0; count < 17; ++count) {
        game.run("scan 192.0.2.30 &");
    }
    static_cast<void>(game.read());
    game.advance(135s);
    CHECK(new_lines(game).empty());
    std::string first;
    for (int step = 0; step < 200 && first.empty(); ++step) {
        game.advance(10ms);
        first = new_lines(game);
    }
    CHECK(first == "d[1 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/");
}

TEST_CASE("a command that keeps the shell busy shares the speed with the background") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.99");
    static_cast<void>(game.read());
    game.advance(4s);
    CHECK(show(game.read().progress) ==
          "n[[##########..............................] ]d[25 %, 12.0 s]");
    game.advance(11990ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "d[1 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/"
                             "w[scan: nobody at 192.0.2.99]/");
    CHECK(show(game.read().prompt) == "p[ann@box:~$ ]");
}

TEST_CASE("Ctrl+C stops only the command that keeps the shell busy") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    static_cast<void>(game.read());
    game.stop();
    CHECK(new_lines(game).empty());
    game.run("scan 192.0.2.99");
    game.advance(2s);
    game.stop();
    CHECK(new_lines(game).ends_with("c[scan 192.0.2.99]/d[scan stopped]/"));
    // 100 of 800 units are done, and the other ones get the full speed.
    game.advance(6990ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "d[1 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/");
}

TEST_CASE("tasks lists the number, the progress, the time left and the line of each task") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "tasks") == "d[nothing runs]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.run("get photo.dat &");
    game.run("scan 192.0.2.30 | grep port &");
    static_cast<void>(game.read());
    CHECK(answer(game, "tasks") == "n[[1]   ]d[0 %, 5.0 s    ]c[get photo.dat]/"
                                   "n[[2]   ]d[0 %, 16.0 s   ]c[scan 192.0.2.30 | grep port]/");
    game.advance(3s);
    CHECK(answer(game, "tasks") == "n[[1]   ]d[60 %, 2.0 s    ]c[get photo.dat]/"
                                   "n[[2]   ]d[18 %, 13.0 s   ]c[scan 192.0.2.30 | grep port]/");
    game.advance(2s);
    CHECK(new_lines(game) == "d[1 finished: get photo.dat]/n[got photo.dat]/");
    CHECK(answer(game, "tasks | grep scan") ==
          "n[[2]   ]d[31 %, 5.5 s   ]c[scan 192.0.2.30 | grep port]/");
    CHECK(answer(game, "tasks 2") == "w[tasks does not use 2]/");
    game.advance(6s);
    static_cast<void>(game.read());
    CHECK(answer(game, "tasks") == "d[nothing runs]/");
}

TEST_CASE("tasks starts the lines in the same column, also with two digits") {
    Simulation game = start_with_depot();
    for (int count = 0; count < 10; ++count) {
        game.run("scan 192.0.2.30 &");
    }
    static_cast<void>(game.read());
    const std::string rows = answer(game, "tasks");
    CHECK(rows.starts_with("n[[1]    ]d[0 %, 80.0 s   ]c[scan 192.0.2.30]/n[[2]    ]"));
    CHECK(rows.ends_with("/n[[10]   ]d[0 %, 80.0 s   ]c[scan 192.0.2.30]/"));
}

TEST_CASE("first gives a task three parts of the speed, and each other task one") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.98 &");
    game.run("scan 192.0.2.99 &");
    static_cast<void>(game.read());
    CHECK(answer(game, "first 2") == "d[2 is first: scan 192.0.2.98]/");
    // 3 of 5 parts, so 800 units need 13.34 seconds.
    game.advance(13330ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "d[2 finished: scan 192.0.2.98]/w[scan: nobody at 192.0.2.98]/");
    // The other two then have half of the speed each: 266.8 units are done.
    game.advance(10660ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game).starts_with("d[1 finished: scan 192.0.2.30]/"));
}

TEST_CASE("the time left counts a step that the task needs only in part") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.98 &");
    game.run("scan 192.0.2.99 &");
    game.run("first 2");
    game.advance(30ms);
    static_cast<void>(game.read());
    // 1330 steps and a third of a step.
    CHECK(answer(game, "tasks | grep 98") == "n[[2]   ]d[0 %, 13.4 s   ]c[scan 192.0.2.98]/");
}

TEST_CASE("only one task is first") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.99 &");
    game.run("first 1");
    game.run("first 2");
    game.run("first 2");
    static_cast<void>(game.read());
    CHECK(answer(game, "tasks") == "n[[1]   ]d[0 %, 32.0 s   ]c[scan 192.0.2.30]/"
                                   "n[[2]   ]d[0 %, 10.7 s   ]c[scan 192.0.2.99]/");
}

TEST_CASE("a new task gets one part when a different task is first") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.30 &");
    game.run("first 1");
    game.run("scan 192.0.2.99");
    static_cast<void>(game.read());
    CHECK(show(game.read().progress).ends_with("d[0 %, 32.0 s]"));
}

TEST_CASE("first needs the number of a task that runs") {
    Simulation game = start_with_depot();
    CHECK(answer(game, "first 1") == "w[first: no task 1]/");
    game.run("scan 192.0.2.30 &");
    static_cast<void>(game.read());
    CHECK(answer(game, "first 01") == "d[1 is first: scan 192.0.2.30]/");
    for (const std::string number : {"0", "2", "-1", "1x", "one", "4294967297"}) {
        CHECK(answer(game, "first " + number) == "w[first: no task " + number + "]/");
    }
    CHECK(answer(game, "first") == "w[first needs more: first.usage]/");
    CHECK(answer(game, "first 1 2") == "w[first does not use 2]/");
    game.advance(8s);
    CHECK(new_lines(game).starts_with("d[1 finished: "));
    CHECK(answer(game, "first 1") == "w[first: no task 1]/");
    // The number is not used again.
    CHECK(answer(game, "scan 192.0.2.30 &") == "d[2 started: scan 192.0.2.30]/");
}

TEST_CASE("wait with a number moves the time forward, also with no task") {
    Simulation game = start_with_depot();
    const auto start = game.read().now;
    CHECK(answer(game, "wait 30") == "d[waited 30.0 s]/");
    CHECK(game.read().now == start + 30s);
    CHECK(answer(game, "wait 1") == "d[waited 1.0 s]/");
    CHECK(answer(game, "wait 3600") == "d[waited 3600.0 s]/");
    CHECK(game.read().now == start + 3631s);
}

TEST_CASE("wait with a number stops when a task finishes") {
    Simulation game = start_with_depot();
    const auto start = game.read().now;
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.99 &");
    static_cast<void>(game.read());
    CHECK(answer(game, "first 1") == "d[1 is first: scan 192.0.2.30]/");
    // 800 units with 3 of 4 parts.
    CHECK(answer(game, "wait 30") == "d[1 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/"
                                     "d[waited 10.7 s]/");
    CHECK(game.read().now == start + 10s);
    CHECK(answer(game, "wait 5") == "d[waited 5.0 s]/");
    CHECK(answer(game, "wait 5") == "d[2 finished: scan 192.0.2.99]/"
                                    "w[scan: nobody at 192.0.2.99]/d[waited 0.4 s]/");
}

TEST_CASE("wait with no number stops at the end of the next task") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.run("scan 192.0.2.30 &");
    game.run("get photo.dat &");
    static_cast<void>(game.read());
    CHECK(answer(game, "wait") == "d[2 finished: get photo.dat]/n[got photo.dat]/d[waited 5.0 s]/");
    CHECK(answer(game, "tasks") == "n[[1]   ]d[31 %, 5.5 s   ]c[scan 192.0.2.30]/");
    CHECK(answer(game, "wait") == "d[1 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/"
                                  "d[waited 5.5 s]/");
    CHECK(answer(game, "wait") == "w[wait: for what?]/");
}

TEST_CASE("wait takes only a whole number of seconds from 1 to 3600") {
    Simulation game = start_with_depot();
    const auto start = game.read().now;
    game.run("scan 192.0.2.30 &");
    static_cast<void>(game.read());
    for (const std::string word : {"0", "3601", "-5", "1.5", "5s", "long", "65541", "\"\""}) {
        const std::string shown = word == "\"\"" ? "" : word;
        CHECK(answer(game, "wait " + word) == "w[wait: " + shown + " is not 1 to 3600]/");
    }
    CHECK(answer(game, "wait 1 2") == "w[wait does not use 2]/");
    CHECK(game.read().now == start);
}

TEST_CASE("disconnect stops each copy that runs, and no other task") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.run("get photo.dat &");
    game.run("scan 192.0.2.30 &");
    game.run("get list.txt &");
    game.advance(2s);
    static_cast<void>(game.read());
    CHECK(answer(game, "disconnect") ==
          "d[1 stopped: get photo.dat]/d[3 stopped: get list.txt]/n[left 192.0.2.20]/");
    CHECK(answer(game, "tasks") == "n[[2]   ]d[8 %, 7.4 s   ]c[scan 192.0.2.30]/");
    CHECK(answer(game, "wait") == "d[2 finished: scan 192.0.2.30]/n[192.0.2.30 has no port]/"
                                  "d[waited 7.4 s]/");
    game.advance(1min);
    CHECK(new_lines(game).empty());
    CHECK(answer(game, "ls loot").empty());
}

// The player deletes the file while the copy runs. This is the only change that a command
// can make.
TEST_CASE("get copies the file as it was at the start of the copy") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 2210 -u mia -p \"tin roof\"", 2s) ==
          "n[mia is on 192.0.2.20]/");
    CHECK(answer(game, "get letter.txt &") == "d[1 started: get letter.txt]/");
    CHECK(answer(game, "rm letter.txt").empty());
    CHECK(answer(game, "ls").empty());
    CHECK(answer(game, "wait") ==
          "d[1 finished: get letter.txt]/n[got letter.txt]/d[waited 1.0 s]/");
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(answer(game, "cat loot/letter.txt") == "n[hello]/");
}

TEST_CASE("steps of 1, 16 and 250 ms give the same result with three tasks") {
    struct Entry {
        std::string_view line;
        std::chrono::milliseconds pause;
    };
    constexpr std::array entries{
        Entry{.line = "connect 192.0.2.20 80", .pause = 2003ms},
        Entry{.line = "get photo.dat &", .pause = 517ms},
        Entry{.line = "scan 192.0.2.20 | grep ferry &", .pause = 1009ms},
        Entry{.line = "get list.txt &", .pause = 33ms},
        Entry{.line = "first 3", .pause = 1201ms},
        Entry{.line = "tasks", .pause = 6ms},
        Entry{.line = "wait", .pause = 7ms},
        Entry{.line = "scan 192.0.2.30", .pause = 2222ms},
        Entry{.line = "tasks", .pause = 13001ms},
        Entry{.line = "tasks", .pause = 5ms},
        Entry{.line = "wait 2", .pause = 3ms},
        Entry{.line = "scan 192.0.2.99 &", .pause = 777ms},
        Entry{.line = "tasks", .pause = 0ms},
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
    CHECK(slowest.contains("d[3 finished: get list.txt]/"));
    CHECK(slowest.contains("d[1 finished: get photo.dat]/"));
    CHECK(slowest.contains("d[2 finished: scan 192.0.2.20 | grep ferry]/n[21 "));
    CHECK(slowest.contains("d[waited "));
    CHECK(play(16ms) == slowest);
    CHECK(play(250ms) == slowest);
}

// The trace: its start delay, noise, its stop and its end.
#include "rakit_test.hpp"
#include "sim/mission.hpp"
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

namespace {

// The trace as text: its state, the time left in milliseconds, and its way from 0 to
// 10000. For example "running 60000 0".
std::string trace_of(Simulation& game) {
    const TraceReading trace = game.read().trace;
    const auto name = [&trace] -> std::string_view {
        switch (trace.state) {
        case TraceState::quiet:
            return "quiet";
        case TraceState::running:
            return "running";
        case TraceState::stopped:
            return "stopped";
        case TraceState::found:
            return "found";
        }
        return "";
    };
    return std::format("{} {} {}", name(), trace.time_left.count(), trace.way);
}

// A game where the player is a guest on the depot since this moment. The depot has a start
// delay of 45 seconds, and its trace needs 60 seconds.
Simulation start_on_depot() {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    return game;
}

} // namespace

TEST_CASE("a trace starts 45 seconds after the connection, with one warning line") {
    Simulation game = start_on_depot();
    CHECK(trace_of(game) == "quiet 0 0");
    game.advance(44990ms);
    CHECK(new_lines(game).empty());
    CHECK(trace_of(game) == "quiet 0 0");
    game.advance(10ms);
    CHECK(new_lines(game) == "w[trace!]/");
    CHECK(trace_of(game) == "running 60000 0");
    game.advance(30s);
    CHECK(new_lines(game).empty());
    CHECK(trace_of(game) == "running 30000 5000");
}

TEST_CASE("the trace finds the player when no time is left, and the connection closes") {
    Simulation game = start_on_depot();
    game.advance(45s + 59990ms);
    static_cast<void>(game.read());
    CHECK(trace_of(game) == "running 10 9998");
    CHECK(game.read().prompt.front().text == "guest@depot:~$ ");
    game.advance(10ms);
    const Reading reading = game.read();
    CHECK(show(reading.new_lines) == "w[192.0.2.20 found you]/");
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
    CHECK(trace_of(game) == "found 0 10000");
    game.advance(1min);
    CHECK(new_lines(game).empty());
    CHECK(trace_of(game) == "found 0 10000");
}

TEST_CASE("the last part of the way can be shorter than one step") {
    Simulation game = start_on_depot();
    game.advance(45s + 10ms);
    // From here, 119,980 half milliseconds stay, and each step does 30 of them.
    game.run("scan 192.0.2.20 &");
    game.advance(39990ms);
    CHECK(trace_of(game) == "running 4 9999");
    game.advance(10ms);
    CHECK(trace_of(game) == "found 0 10000");
}

TEST_CASE("all tasks stop when the trace finds the player") {
    Simulation game = start_on_depot();
    game.advance(45s + 56s);
    static_cast<void>(game.read());
    game.run("scan 192.0.2.30 &");
    game.run("get photo.dat &");
    game.run("get photo.dat");
    static_cast<void>(game.read());
    game.advance(4s);
    const Reading reading = game.read();
    CHECK(show(reading.new_lines) == "d[1 stopped: scan 192.0.2.30]/d[2 stopped: get photo.dat]/"
                                     "d[get stopped]/w[192.0.2.20 found you]/");
    CHECK(reading.progress.empty());
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
    CHECK(answer(game, "tasks") == "d[nothing runs]/");
    game.advance(1min);
    CHECK(new_lines(game).empty());
    CHECK(answer(game, "ls loot").empty());
}

TEST_CASE("a copy that ends in the same step as the trace counts") {
    // photo.dat needs 2.5 seconds.
    Simulation game = start_on_depot();
    game.advance(45s + 57500ms);
    static_cast<void>(game.read());
    CHECK(slow_answer(game, "get photo.dat", 2500ms) ==
          "n[got photo.dat]/w[192.0.2.20 found you]/");
    CHECK(answer(game, "ls loot") == "n[photo.dat]/");

    // One step later, it is too late.
    game = start_on_depot();
    game.advance(45s + 57510ms);
    static_cast<void>(game.read());
    CHECK(slow_answer(game, "get photo.dat", 2500ms) == "d[get stopped]/w[192.0.2.20 found you]/");
    CHECK(answer(game, "ls loot").empty());
}

TEST_CASE("the trace stops with the connection, and the next connection continues it") {
    Simulation game = start_on_depot();
    game.advance(45s + 20s);
    static_cast<void>(game.read());
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(trace_of(game) == "stopped 40000 3333");
    game.advance(10min);
    CHECK(trace_of(game) == "stopped 40000 3333");
    // No second warning, because the trace started before.
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(trace_of(game) == "running 40000 3333");
    game.advance(39990ms);
    CHECK(trace_of(game) == "running 10 9998");
    game.advance(10ms);
    CHECK(new_lines(game) == "w[192.0.2.20 found you]/");
}

TEST_CASE("the start delay also stops with the connection, and then continues") {
    Simulation game = start_on_depot();
    game.advance(40s);
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(trace_of(game) == "quiet 0 0");
    game.advance(10min);
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.advance(4990ms);
    CHECK(new_lines(game).empty());
    game.advance(10ms);
    CHECK(new_lines(game) == "w[trace!]/");
    CHECK(trace_of(game) == "running 60000 0");
}

TEST_CASE("a scan of the connected computer starts its trace at once") {
    Simulation game = start_on_depot();
    CHECK(answer(game, "scan 192.0.2.20 &") == "w[trace!]/d[1 started: scan 192.0.2.20]/");
    CHECK(trace_of(game) == "running 60000 0");
    game.advance(1s);
    CHECK(trace_of(game) == "running 59000 166");
}

TEST_CASE("each noisy command after the start of the trace adds a half to its speed") {
    Simulation game = start_on_depot();
    game.advance(45s);
    CHECK(trace_of(game) == "running 60000 0");
    // Ctrl+C does not take the noise back.
    game.run("scan 192.0.2.20");
    game.stop();
    CHECK(trace_of(game) == "running 40000 0");
    game.advance(10s);
    CHECK(trace_of(game) == "running 30000 2500");
    game.run("scan 192.0.2.20");
    CHECK(trace_of(game) == "running 22500 2500");
    // The end of the scan does not make the trace slower.
    game.advance(10s);
    CHECK(trace_of(game) == "running 12500 5833");
    game.run("scan 192.0.2.20 &");
    game.run("scan 192.0.2.20 &");
    // 25 seconds of the first speed are left, and the speed is 3.
    CHECK(trace_of(game) == "running 8334 5833");
    game.advance(8330ms);
    CHECK(trace_of(game) == "running 4 9998");
    game.advance(10ms);
    CHECK(new_lines(game).ends_with("w[192.0.2.20 found you]/"));
}

TEST_CASE("a scan before the connection makes no noise") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "scan 192.0.2.20", 8s) == depot_ports);
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(trace_of(game) == "quiet 0 0");
    game.advance(44990ms);
    CHECK(new_lines(game).empty());
}

TEST_CASE("a scan of a different computer makes no noise") {
    Simulation game = start_on_depot();
    CHECK(slow_answer(game, "scan 192.0.2.30", 8s) == "n[192.0.2.30 has no port]/");
    CHECK(slow_answer(game, "scan 192.0.2.99", 8s) == "w[scan: nobody at 192.0.2.99]/");
    CHECK(slow_answer(game, "scan 192.0.2.1", 8s) == "n[192.0.2.1 has no port]/");
    CHECK(trace_of(game) == "quiet 0 0");
}

TEST_CASE("a scan that still runs when the connection opens counts at that moment") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.20 &");
    game.run("scan 192.0.2.30 &");
    game.run("scan 192.0.2.20 &");
    static_cast<void>(game.read());
    // Four tasks, so the connection needs 8 seconds. The first scan starts the trace, and
    // the other one makes it faster.
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 8s) == "n[guest is on 192.0.2.20]/w[trace!]/");
    CHECK(trace_of(game) == "running 40000 0");
    // Each scan counts one time.
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 8s) == "n[guest is on 192.0.2.20]/");
    CHECK(trace_of(game) == "running 40000 0");
}

TEST_CASE("one scan counts only once, also when a second connection opens during it") {
    Simulation game = start_on_depot();
    game.run("scan 192.0.2.20 &");
    CHECK(answer(game, "disconnect").contains("192.0.2.20"));
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 4s) == "n[guest is on 192.0.2.20]/");
    // The scan started the trace, and that adds nothing to its speed.
    CHECK(trace_of(game) == "running 60000 0");
}

TEST_CASE("a scan that ends before the connection opens makes no noise") {
    Simulation game = start_with_depot();
    game.run("scan 192.0.2.20 &");
    game.advance(6010ms);
    static_cast<void>(game.read());
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 5s) == "d[1 finished: scan 192.0.2.20]/" +
                                                                std::string(depot_ports) +
                                                                "n[guest is on 192.0.2.20]/");
    CHECK(trace_of(game) == "quiet 0 0");
}

TEST_CASE("a connection through a weak service starts the trace when it opens") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 21 -u guest", 1990ms).empty());
    CHECK(trace_of(game) == "quiet 0 0");
    game.advance(10ms);
    CHECK(new_lines(game) == "n[guest is on 192.0.2.20]/w[trace!]/");
    CHECK(trace_of(game) == "running 60000 0");
    // The next one through this service makes the trace faster.
    CHECK(answer(game, "disconnect") == "n[left 192.0.2.20]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 21 -u guest", 1990ms).empty());
    CHECK(trace_of(game) == "stopped 60000 0");
    game.advance(10ms);
    CHECK(new_lines(game) == "n[guest is on 192.0.2.20]/");
    CHECK(trace_of(game) == "running 40000 0");
}

TEST_CASE("a login with the right password makes no noise") {
    for (const std::string_view port : {"21", "2210"}) {
        Simulation game = start_with_depot();
        CHECK(slow_answer(game,
                          "connect 192.0.2.20 " + std::string(port) + " -u mia -p \"tin roof\"",
                          2s) == "n[mia is on 192.0.2.20]/");
        CHECK(trace_of(game) == "quiet 0 0");
    }
}

TEST_CASE("a wrong login makes a trace faster only when it started before") {
    Simulation game = start_with_depot();
    CHECK(slow_answer(game, "connect 192.0.2.20 2210 -u mia -p no", 2s) ==
          "w[connect: wrong login]/");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    CHECK(trace_of(game) == "quiet 0 0");
    game.advance(45s);
    CHECK(trace_of(game) == "running 60000 0");
    game.run("disconnect");
    static_cast<void>(game.read());
    // It counts when it starts.
    game.run("connect 192.0.2.20 2210 -u mia -p no");
    CHECK(trace_of(game) == "stopped 40000 0");
    game.advance(2s);
    CHECK(new_lines(game).ends_with("w[connect: wrong login]/"));
    CHECK(trace_of(game) == "stopped 40000 0");
    // These are not a wrong login.
    for (const std::string_view line : {
             "connect 192.0.2.20 2210",
             "connect 192.0.2.20 22",
             "connect 192.0.2.99 21 -u mia -p no",
             "connect 192.0.2.30 21 -u mia -p no",
             "connect 192.0.2.20",
         }) {
        game.run(line);
        game.advance(2s);
        CHECK(trace_of(game) == "stopped 40000 0");
    }
}

TEST_CASE("a scan makes a stopped trace faster") {
    Simulation game = start_on_depot();
    game.advance(45s);
    game.run("disconnect");
    game.run("scan 192.0.2.20 &");
    CHECK(trace_of(game) == "stopped 40000 0");
    // It counted when it started, so it does not count again.
    game.run("connect 192.0.2.20 80");
    game.advance(4s);
    CHECK(trace_of(game) == "running 40000 0");
}

TEST_CASE("wait stops when a trace starts") {
    Simulation game = start_on_depot();
    CHECK(answer(game, "wait 3600") == "w[trace!]/d[waited 45.0 s]/");
    CHECK(trace_of(game) == "running 60000 0");
    // The same with no number, before the copy ends.
    game = start_on_depot();
    game.advance(44s);
    game.run("get photo.dat &");
    static_cast<void>(game.read());
    CHECK(answer(game, "wait") == "w[trace!]/d[waited 1.0 s]/");
    CHECK(answer(game, "wait") == "d[1 finished: get photo.dat]/n[got photo.dat]/d[waited 1.5 s]/");
    CHECK(trace_of(game) == "running 58500 250");
}

TEST_CASE("wait stops when 15 seconds are left, and then does nothing") {
    Simulation game = start_on_depot();
    game.advance(45s);
    static_cast<void>(game.read());
    CHECK(answer(game, "wait 44") == "d[waited 44.0 s]/");
    CHECK(answer(game, "wait 44") == "d[waited 1.0 s]/w[wait: only 15.0 s]/");
    CHECK(trace_of(game) == "running 15000 7500");
    CHECK(answer(game, "wait 1") == "w[wait: only 15.0 s]/");
    CHECK(answer(game, "wait") == "w[wait: only 15.0 s]/");
    CHECK(trace_of(game) == "running 15000 7500");
    game.advance(7650ms);
    CHECK(answer(game, "wait 1") == "w[wait: only 7.4 s]/");
    CHECK(trace_of(game) == "running 7350 8775");
    // The limit is only for a trace that runs.
    game.run("disconnect");
    static_cast<void>(game.read());
    CHECK(answer(game, "wait 60") == "d[waited 60.0 s]/");
    CHECK(trace_of(game) == "stopped 7350 8775");
}

TEST_CASE("the 15 seconds for wait are the ones on the clock, also with a fast trace") {
    Simulation game = start_on_depot();
    game.advance(45s);
    game.run("scan 192.0.2.20 &");
    static_cast<void>(game.read());
    CHECK(trace_of(game) == "running 40000 0");
    game.run("first 1");
    static_cast<void>(game.read());
    CHECK(answer(game, "wait 7") == "d[waited 7.0 s]/");
    CHECK(answer(game, "wait").ends_with("d[waited 1.0 s]/"));
    CHECK(answer(game, "wait 60") == "d[waited 17.0 s]/w[wait: only 15.0 s]/");
    CHECK(trace_of(game) == "running 15000 6250");
}

TEST_CASE("the reading keeps the trace of the last connection, and each computer has its own") {
    Mission mission = mission_with_depot();
    Computer second = mission.others.front();
    second.name = "store";
    second.address = "192.0.2.21";
    second.trace = {.start_delay = 1s, .length = 7s};
    mission.others.push_back(second);
    Simulation game = start(mission);
    CHECK(slow_answer(game, "connect 192.0.2.20 21 -u guest", 2s) ==
          "n[guest is on 192.0.2.20]/w[trace!]/");
    game.advance(30s);
    game.run("disconnect");
    CHECK(trace_of(game) == "stopped 30000 5000");
    static_cast<void>(slow_answer(game, "connect 192.0.2.21 80", 2s));
    CHECK(trace_of(game) == "quiet 0 0");
    game.advance(1s);
    CHECK(trace_of(game) == "running 7000 0");
    // This noise is only for the trace of the depot.
    game.run("scan 192.0.2.20");
    CHECK(trace_of(game) == "running 7000 0");
    game.stop();
    game.run("disconnect");
    CHECK(trace_of(game) == "stopped 7000 0");
    static_cast<void>(slow_answer(game, "connect 192.0.2.20 80", 2s));
    CHECK(trace_of(game) == "running 20000 5000");
}

TEST_CASE("a trace that found the player finds them again at once at the next connection") {
    Simulation game = start_on_depot();
    game.advance(105s);
    CHECK(trace_of(game) == "found 0 10000");
    CHECK(slow_answer(game, "connect 192.0.2.20 80", 2s) == "n[guest is on 192.0.2.20]/");
    game.advance(10ms);
    CHECK(new_lines(game) == "w[192.0.2.20 found you]/");
    CHECK(show(game.read().prompt) == "p[ann@box:~$ ]");
}

TEST_CASE("steps of 1, 16 and 250 ms give the same trace") {
    struct Entry {
        std::string_view line;
        std::chrono::milliseconds pause;
    };
    constexpr std::array entries{
        Entry{.line = "scan 192.0.2.20 &", .pause = 1503ms},
        Entry{.line = "connect 192.0.2.20 21 -u guest", .pause = 4007ms},
        Entry{.line = "get photo.dat &", .pause = 1201ms},
        Entry{.line = "scan 192.0.2.20 &", .pause = 333ms},
        Entry{.line = "disconnect", .pause = 7ms},
        Entry{.line = "disconnect", .pause = 1ms},
        Entry{.line = "connect 192.0.2.20 2210 -u mia -p no", .pause = 6009ms},
        Entry{.line = "connect 192.0.2.20 80", .pause = 6222ms},
        Entry{.line = "wait 600", .pause = 6ms},
        Entry{.line = "wait 600", .pause = 3ms},
        Entry{.line = "wait 600", .pause = 13ms},
        Entry{.line = "get photo.dat", .pause = 7ms},
    };
    const auto play = [&entries](std::chrono::milliseconds longest) {
        Simulation game = start_with_depot();
        std::string all;
        for (const Entry& entry : entries) {
            game.run(entry.line);
            for (std::chrono::milliseconds left = entry.pause; left > 0ms; left -= longest) {
                game.advance(std::min(left, longest));
            }
            // One after the other, because each reading takes the new lines.
            all += new_lines(game);
            all += trace_of(game) + "\n";
        }
        game.advance(15s);
        all += new_lines(game);
        return all + trace_of(game);
    };
    const std::string slowest = play(1ms);
    CHECK(slowest.contains("w[trace!]/"));
    CHECK(slowest.contains("w[connect: wrong login]/"));
    CHECK(slowest.contains("stopped "));
    CHECK(slowest.contains("w[wait: only 15.0 s]/"));
    CHECK(slowest.ends_with("w[192.0.2.20 found you]/found 0 10000"));
    CHECK(play(16ms) == slowest);
    CHECK(play(250ms) == slowest);
}

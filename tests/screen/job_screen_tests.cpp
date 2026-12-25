// The job on the screen: its panel with the goals, the two end screens and the restart.
#include "command_line/command_line.hpp"
#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "screen/screen.hpp"
#include "sim/mission.hpp"
#include "test_screen.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std::chrono_literals;
using no_route_home::test::box_at;
using no_route_home::test::drawn_box_at;
using no_route_home::test::overlap;
using no_route_home::test::TestScreen;
using no_route_home::test::text_at;
namespace screen = no_route_home::screen;

namespace {

constexpr std::string_view noisy_way = "connect 203.0.113.41 21 -u guest";
constexpr std::string_view quiet_way = "connect 203.0.113.41 2210 -u trainee -p watermark";

constexpr std::array sizes{
    screen::Size{.width = 1280, .height = 720},  screen::Size{.width = 1600, .height = 900},
    screen::Size{.width = 1920, .height = 1200}, screen::Size{.width = 3440, .height = 1440},
    screen::Size{.width = 1440, .height = 960},  screen::Size{.width = 1290, .height = 920},
    screen::Size{.width = 1280, .height = 960},  screen::Size{.width = 1280, .height = 1024},
    screen::Size{.width = 1000, .height = 1000}, screen::Size{.width = 1280, .height = 1400},
};

bool is_inside(const rkui_rect& box, const rkui_rect& area) {
    return box.x >= area.x && box.y >= area.y && box.x + box.width <= area.x + area.width &&
           box.y + box.height <= area.y + area.height;
}

// The marks of the goals, for example "xx-".
std::string marks_of(const TestScreen& test) {
    std::string marks;
    for (const rkui_element goal : test.find_all(".goal")) {
        marks += test.style_of(goal, "color") == "rgb(143, 214, 207)" ? 'x' : '-';
    }
    CHECK(std::ranges::count(marks, 'x') == std::ssize(test.find_all(".check")));
    return marks;
}

// All rows of the end screen, each with a / at its end.
std::string end_of(const TestScreen& test) {
    std::string all;
    for (const rkui_element row : test.find_all(".end-row")) {
        all += test.text_of(row) + "/";
    }
    return all;
}

// No panel is in front of an end of the route or its name.
void check_route_is_free(const TestScreen& test) {
    for (const std::string_view end :
         {"#you .label", "#you .ring", "#target .label", "#target .ring"}) {
        const rkui_rect box = drawn_box_at(test, end);
        CHECK(!overlap(box, box_at(test, "#job")));
        CHECK(!overlap(box, box_at(test, "#trace")));
        CHECK(!overlap(box, box_at(test, "#panel")));
    }
}

// Gets the file and leaves one log behind.
void get_prices(const TestScreen& test, std::string_view connect) {
    test.run(connect);
    test.pass(2s);
    test.run("get /shared/sales/prices-2005.dat");
    test.pass(40s);
}

void win(const TestScreen& test) {
    get_prices(test, quiet_way);
    test.run("rm /log/0303-234002.log");
    test.run("disconnect");
}

void lose(const TestScreen& test) {
    test.run(noisy_way);
    test.pass(2s + 60s);
}

} // namespace

TEST_CASE("the panel of the job shows the job and its three goals from the start") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update());
    CHECK(text_at(test, "#job-title").contains("Marrowby Paper"));
    CHECK(text_at(test, "#job-text").contains("203.0.113.41"));
    const std::vector<rkui_element> goals = test.find_all(".goal");
    REQUIRE(goals.size() == 3);
    CHECK(test.text_of(goals[0]) == "Get prices-2005.dat");
    CHECK(test.text_of(goals[1]) == "Leave no log on 203.0.113.41");
    CHECK(test.text_of(goals[2]) == "Disconnect");
    CHECK(marks_of(test) == "---");
    CHECK(test.find_all("#end").empty());
    CHECK(test.problems.empty());
}

TEST_CASE("a goal gets its mark when it is done") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    get_prices(test, quiet_way);
    REQUIRE(test.update());
    CHECK(marks_of(test) == "x--");
    test.run("rm /log/0303-234002.log");
    REQUIRE(test.update());
    CHECK(marks_of(test) == "xx-");
    test.run("disconnect");
    REQUIRE(test.update());
    CHECK(marks_of(test) == "xxx");
    CHECK(test.problems.empty());
}

TEST_CASE("the panel of the job is in the window, covers no other panel, and has all its text") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run(noisy_way);
    test.pass(2s);
    for (const screen::Size size : sizes) {
        REQUIRE(test.update(size.width, size.height));
        const rkui_rect job = box_at(test, "#job");
        CHECK(is_inside(job, {.x = 0, .y = 0, .width = size.width, .height = size.height}));
        CHECK(!overlap(job, box_at(test, "#top")));
        CHECK(!overlap(job, box_at(test, "#panel")));
        CHECK(!overlap(job, box_at(test, "#trace")));
        CHECK(!overlap(box_at(test, "#trace"), box_at(test, "#panel")));
        CHECK(is_inside(box_at(test, "#job-text"), job));
        CHECK(is_inside(test.box_of(test.find_all(".goal").back()), job));
    }
}

TEST_CASE("the panels do not cover the route to a computer") {
    struct Way {
        std::string_view connect;
        // Until the trace runs, because its panel is higher then.
        std::chrono::seconds time;
    };
    for (const auto& [connect, time] : {
             Way{.connect = noisy_way, .time = 2s},
             Way{.connect = "connect 203.0.113.40 80", .time = 2s + 120s},
         }) {
        const TestScreen test;
        REQUIRE(test.screen != nullptr);
        test.run(connect);
        test.pass(time);
        REQUIRE(test.update());
        CHECK(test.find_all("#trace-clock").size() == 1);
        // In a window with less width, the city has not enough space beside the shell.
        for (const screen::Size size : std::span(sizes).first(4)) {
            REQUIRE(test.update(size.width, size.height));
            check_route_is_free(test);
        }
    }
}

TEST_CASE("the end of a complete mission shows the time used, and that no trace started") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.pass(1h + 5s);
    get_prices(test, quiet_way);
    test.run("rm /log/0304-004007.log");
    REQUIRE(test.update());
    CHECK(test.find_all("#end").empty());
    test.run("disconnect");
    REQUIRE(test.update());
    CHECK(text_at(test, "#end-title") == "Job complete");
    // 42 seconds for the connection and the copy.
    CHECK(end_of(test) == "Time used: 60:47/"
                          "No trace started./");
    CHECK(text_at(test, "#end-key") == "Press Enter to start again");
    CHECK(test.problems.empty());
}

TEST_CASE("the end of a complete mission also says that a trace started") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    get_prices(test, noisy_way);
    test.run("rm /log/0303-234002.log");
    test.run("disconnect");
    REQUIRE(test.update());
    CHECK(end_of(test) == "Time used: 00:42/"
                          "A trace started, but it did not find you./");
}

TEST_CASE("the end after a trace shows its cause, the noise and the open goal") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run(noisy_way);
    test.pass(2s + 10s);
    test.run("scan 203.0.113.41 &");
    test.run("scan 203.0.113.41 &");
    test.pass(50s);
    REQUIRE(test.update());
    CHECK(text_at(test, "#end-title") == "The trace found you");
    CHECK(end_of(test) == "A noisy command started the trace./"
                          "Noisy commands that made it faster: 2/"
                          "Goal not done: Get prices-2005.dat/");
    CHECK(test.problems.empty());
}

TEST_CASE("the end after a trace that started with no noise names the time") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    get_prices(test, quiet_way);
    test.pass(65s);
    REQUIRE(test.update());
    CHECK(end_of(test) == "You were connected for too long, so a trace started./"
                          "Noisy commands that made it faster: 0/"
                          "Goal not done: Leave no log on 203.0.113.41/");
}

TEST_CASE("the end of a mission without a job names no goal") {
    no_route_home::sim::Mission mission = no_route_home::mission::first_mission();
    mission.job.reset();
    const TestScreen test(NO_ROUTE_HOME_ASSETS, {}, false, std::move(mission));
    REQUIRE(test.screen != nullptr);
    lose(test);
    REQUIRE(test.update());
    CHECK(test.find_all(".goal").empty());
    CHECK(end_of(test) == "A noisy command started the trace./"
                          "Noisy commands that made it faster: 0/");
}

TEST_CASE("the end screen is in front of the shell, and has all its text") {
    for (const auto& end : {win, lose}) {
        const TestScreen test;
        REQUIRE(test.screen != nullptr);
        end(test);
        for (const screen::Size size : sizes) {
            REQUIRE(test.update(size.width, size.height));
            const rkui_rect box = box_at(test, "#end");
            CHECK(is_inside(box, box_at(test, "#panel")));
            CHECK(is_inside(box_at(test, "#end-title"), box));
            CHECK(is_inside(box_at(test, "#end-key"), box));
        }
    }
}

TEST_CASE("Enter starts the mission again, but only one second after the end screen opens") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    lose(test);
    REQUIRE(test.update());
    const std::string early = test.style_of(test.find_all("#end-key")[0], "color");
    test.pass(999ms);
    test.screen->enter();
    REQUIRE(test.update());
    REQUIRE(test.find_all("#end-key").size() == 1);
    CHECK(test.style_of(test.find_all("#end-key")[0], "color") == early);
    test.pass(1ms);
    REQUIRE(test.update());
    CHECK(test.style_of(test.find_all("#end-key")[0], "color") != early);
    test.screen->enter();
    REQUIRE(test.update());
    CHECK(test.find_all("#end").empty());
}

// For example after the sleep mode.
TEST_CASE("a very long frame does not open the end screen for the Enter key") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    lose(test);
    test.screen->advance(1h);
    test.screen->enter();
    REQUIRE(test.update());
    CHECK(test.find_all("#end").size() == 1);
}

TEST_CASE("after a restart, all is as at the start of the game") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    get_prices(test, noisy_way);
    test.pass(1min);
    test.screen->enter();
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 2);
    CHECK(rows[0] == "To see all commands, type help");
    CHECK(rows[1] == "wren@laptop:~$  ");
    CHECK(text_at(test, "#clock") == "Thu 3 Mar 2005, 23:40");
    CHECK(text_at(test, "#no-trace") == "No trace");
    CHECK(marks_of(test) == "---");
    test.run("ls loot");
    REQUIRE(test.update());
    CHECK(test.rows().size() == 3);
    CHECK(test.problems.empty());
}

TEST_CASE("a player who lost can win after the restart, and start again") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    for (int count = 0; count < 2; ++count) {
        lose(test);
        test.pass(1s);
        test.screen->enter();
        win(test);
        REQUIRE(test.update());
        CHECK(text_at(test, "#end-title") == "Job complete");
        // The second end screen also waits for one second.
        test.screen->enter();
        REQUIRE(test.update());
        CHECK(test.find_all("#end").size() == 1);
        test.pass(1s);
        test.screen->enter();
        REQUIRE(test.update());
        CHECK(test.find_all("#end").empty());
    }
}

TEST_CASE("after a restart the old commands are there, but not the text of the last line") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run(noisy_way);
    test.pass(2s);
    test.screen->type("disconn");
    test.pass(60s);
    // The keys for the line do nothing while the end screen is open.
    test.screen->type("x");
    test.screen->erase();
    test.screen->older();
    test.screen->move(no_route_home::command_line::Move::start);
    test.screen->erase_next();
    test.screen->newer();
    test.screen->complete();
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ disconn ");
    test.pass(1s);
    test.screen->enter();
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$  ");
    test.screen->older();
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ " + std::string(noisy_way) + " ");
}

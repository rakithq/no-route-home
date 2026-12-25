#include "command_line/command_line.hpp"
#include "mission/first_mission.hpp"
#include "rakit_test.hpp"
#include "rakit_ui.h"
#include "screen/screen.hpp"
#include "test_folder.hpp"
#include "test_screen.hpp"
#include "test_texts.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace std::chrono_literals;
using no_route_home::command_line::Move;
using no_route_home::test::AssetsWithout;
using no_route_home::test::TestScreen;

namespace {

float right_of(const rkui_rect& box) {
    return box.x + box.width;
}

float bottom_of(const rkui_rect& box) {
    return box.y + box.height;
}

} // namespace

TEST_CASE("the screen starts with the word help and the prompt, and with no warning") {
    const TestScreen test(NO_ROUTE_HOME_ASSETS, {}, true);
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 2);
    CHECK(rows[0] == "To see all commands, type help");
    CHECK(rows[1] == "wren@laptop:~$  ");
    CHECK(test.problems.empty());
}

TEST_CASE("the top bar shows the name and the address of the laptop") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update());
    REQUIRE(test.find_all("#top").size() == 1);
    REQUIRE(test.find_all("#name").size() == 1);
    REQUIRE(test.find_all("#address").size() == 1);
    CHECK(test.text_of(test.find_all("#name")[0]) == "laptop");
    CHECK(test.text_of(test.find_all("#address")[0]) == "198.51.100.7");
    const rkui_rect bar = test.box_of(test.find_all("#top")[0]);
    CHECK(bar.x == 0.0F);
    CHECK(bar.y == 0.0F);
    CHECK(std::abs(bar.width - 1600.0F) < 1.0F);
    CHECK(bottom_of(bar) < test.box_of(test.find_all("#panel")[0]).y);
}

TEST_CASE("the top bar shows the date and the time of the game clock") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update());
    REQUIRE(test.find_all("#clock").size() == 1);
    CHECK(test.text_of(test.find_all("#clock")[0]) == "Thu 3 Mar 2005, 23:40");
    CHECK(test.box_of(test.find_all("#clock")[0]).x >
          right_of(test.box_of(test.find_all("#address")[0])));
    test.pass(59s);
    REQUIRE(test.update());
    CHECK(test.text_of(test.find_all("#clock")[0]) == "Thu 3 Mar 2005, 23:40");
    test.pass(1s);
    REQUIRE(test.update());
    CHECK(test.text_of(test.find_all("#clock")[0]) == "Thu 3 Mar 2005, 23:41");
    test.pass(24min);
    REQUIRE(test.update());
    CHECK(test.text_of(test.find_all("#clock")[0]) == "Fri 4 Mar 2005, 00:05");
    CHECK(test.problems.empty());
}

TEST_CASE(
    "a slow command shows its progress above the typed text, and Enter waits for the prompt") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("scan 203.0.113.41");
    test.pass(4s);
    test.run("ls");
    REQUIRE(test.update());
    std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 3);
    CHECK(rows[0] == "wren@laptop:~$ scan 203.0.113.41");
    CHECK(rows[1] == "[####################....................] 50 %, 4.0 s left");
    CHECK(rows[2] == "ls ");
    test.pass(4s);
    REQUIRE(test.update());
    // The table has 3 rows.
    rows = test.rows();
    REQUIRE(rows.size() == 5);
    CHECK(rows[4] == "wren@laptop:~$ ls ");
    test.screen->enter();
    REQUIRE(test.update());
    CHECK(test.rows()[5].contains("loot/"));
}

TEST_CASE("a task in the background leaves the prompt free, and its output comes above it") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("scan 203.0.113.41 | grep ferry &");
    test.run("tasks");
    test.screen->type("ca");
    test.pass(8s);
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 7);
    CHECK(rows[1] == "[1] started: scan 203.0.113.41 | grep ferry");
    CHECK(rows[3] == "[1]   0 %, 8.0 s left   scan 203.0.113.41 | grep ferry");
    CHECK(rows[4] == "[1] finished: scan 203.0.113.41 | grep ferry");
    CHECK(rows[5].starts_with("21 "));
    CHECK(rows[6] == "wren@laptop:~$ ca ");
    CHECK(test.problems.empty());
}

TEST_CASE("wait moves the clock in the top bar") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("wait 90");
    REQUIRE(test.update());
    CHECK(test.text_of(test.find_all("#clock")[0]) == "Thu 3 Mar 2005, 23:41");
    CHECK(test.rows()[1] == "Waited 90.0 s");
}

TEST_CASE("Ctrl+C stops the slow command, and the typed text stays") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("scan 203.0.113.41");
    test.screen->type("ls");
    test.screen->stop();
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 3);
    CHECK(rows[1] == "scan: stopped");
    CHECK(rows[2] == "wren@laptop:~$ ls ");
}

// For example while the player moves the edge of the window on Windows, or after
// the sleep mode.
TEST_CASE("a very long frame moves the game forward by 250 ms") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("scan 203.0.113.41");
    for (int count = 0; count < 31; ++count) {
        test.screen->advance(1h);
    }
    REQUIRE(test.update());
    CHECK(test.rows()[1].ends_with(" 96 %, 0.3 s left"));
    test.screen->advance(250ms);
    REQUIRE(test.update());
    CHECK(test.rows().size() == 5);
}

TEST_CASE("the parts of a millisecond in the time of the frames are not lost") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("scan 203.0.113.41");
    // 8 seconds with 60 frames in each second.
    for (int count = 0; count < 479; ++count) {
        test.screen->advance(16'666'667ns);
    }
    REQUIRE(test.update());
    CHECK(test.rows().size() == 3);
    test.screen->advance(16'666'667ns);
    REQUIRE(test.update());
    CHECK(test.rows().size() == 5);
}

TEST_CASE("the city fills the window, also a high one") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    constexpr float width = 1280.0F;
    for (const float height : {500.0F, 720.0F, 1400.0F}) {
        REQUIRE(test.update(width, height));
        REQUIRE(test.find_all("#city").size() == 1);
        const rkui_rect city = test.box_of(test.find_all("#city")[0]);
        // With not enough width, the west of the city is cut off, behind the shell.
        CHECK(std::abs(city.x - std::min(0.0F, width - city.width)) < 1.0F);
        CHECK(city.y == 0.0F);
        CHECK(std::abs(city.height - height) < 1.0F);
        // The picture keeps its form.
        CHECK(std::abs(city.width - (height * 16.0F / 9.0F)) < 1.0F);
    }
}

TEST_CASE("a typed key is in the next frame, and Backspace deletes it") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.screen->type("l");
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ l ");
    test.screen->type("x");
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ lx ");
    test.screen->erase();
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ l ");
}

TEST_CASE("Enter runs the line, and the files of the laptop show in the next frame") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("ls");
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 3);
    CHECK(rows[0] == "wren@laptop:~$ ls");
    CHECK(rows[1].contains("loot/"));
    CHECK(rows[2] == "wren@laptop:~$  ");
    CHECK(test.problems.empty());
}

TEST_CASE("clear leaves only the prompt on the screen") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("ls");
    test.run("clear");
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 1);
    CHECK(rows[0] == "wren@laptop:~$  ");
}

TEST_CASE("each line of the help fits in one row of the panel") {
    for (const std::string_view command : {
             "",
             "help",
             "ls",
             "cd",
             "cat",
             "grep",
             "rm",
             "scan",
             "connect",
             "disconnect",
             "get",
             "tasks",
             "first",
             "wait",
             "clear",
         }) {
        const TestScreen test;
        REQUIRE(test.screen != nullptr);
        test.run("help " + std::string(command));
        REQUIRE(test.update());
        // The typed line, the help and the prompt. The panel has 17 rows. The noisy commands
        // have one more line.
        const bool noisy = command == "scan" || command == "connect";
        std::size_t lines = noisy ? 5 : 4;
        if (command.empty()) {
            lines = 15;
        }
        CHECK(test.rows().size() == 1 + lines + 1);
        CHECK(test.rows().front().starts_with("wren@laptop:~$ help"));
        CHECK(test.problems.empty());
    }
}

TEST_CASE("each style of a part is a class of the style sheet") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("ls");
    test.run("dance");
    REQUIRE(test.update());
    REQUIRE(test.find_all(".prompt").size() == 3);
    REQUIRE(test.find_all(".command").size() == 2);
    REQUIRE(test.find_all(".normal").size() == 1);
    REQUIRE(test.find_all(".warning").size() == 1);
    REQUIRE(test.find_all(".caret").size() == 1);
    CHECK(test.text_of(test.find_all(".prompt")[0]) == "wren@laptop:~$ ");
    CHECK(test.text_of(test.find_all(".command")[0]) == "ls");
    CHECK(test.text_of(test.find_all(".normal")[0]).contains("loot/"));
    CHECK(test.text_of(test.find_all(".warning")[0]).starts_with("dance:"));
}

TEST_CASE("the caret is directly after the typed text") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.screen->type("ls");
    REQUIRE(test.update());
    const rkui_rect text = test.box_of(test.find_all(".command")[0]);
    const rkui_rect caret = test.box_of(test.find_all(".caret")[0]);
    CHECK(std::abs(caret.x - right_of(text)) < 1.0F);
    CHECK(std::abs(caret.width - (text.width / 2.0F)) < 1.0F);
}

TEST_CASE("the UI gets only the rows that the panel can show, and the newest ones") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    for (int count = 0; count < 100; ++count) {
        test.run("ls");
    }
    test.screen->type("last");
    REQUIRE(test.update());
    CHECK(test.rows().size() == 17);
    CHECK(test.last_row() == "wren@laptop:~$ last ");
    const rkui_rect panel = test.box_of(test.find_all("#panel")[0]);
    CHECK(bottom_of(test.box_of(test.find_all(".row").back())) <= bottom_of(panel));
}

TEST_CASE("a long line continues in the next row, inside the panel") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.screen->type(std::string(100, 'w'));
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 2);
    CHECK(rows[0] == "wren@laptop:~$ " + std::string(51, 'w'));
    CHECK(rows[1] == std::string(49, 'w') + " ");
    const rkui_rect area = test.box_of(test.find_all("#rows")[0]);
    CHECK(right_of(test.box_of(test.find_all(".command")[0])) <= right_of(area));
}

TEST_CASE("all sizes follow the height of the window") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update(1600.0F, 900.0F));
    const rkui_rect small = test.box_of(test.find_all("#panel")[0]);
    REQUIRE(test.update(3440.0F, 1800.0F));
    const rkui_rect large = test.box_of(test.find_all("#panel")[0]);
    CHECK(std::abs(large.width - (2.0F * small.width)) < 1.0F);
    CHECK(std::abs(large.height - (2.0F * small.height)) < 1.0F);
}

// For example half of a large screen: there the height alone makes the panel too
// wide.
TEST_CASE("the shell panel is never wider than the window") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    REQUIRE(test.update(1280.0F, 1400.0F));
    CHECK(right_of(test.box_of(test.find_all("#panel")[0])) < 1280.0F);
}

TEST_CASE("scroll shows older rows with no caret, and a typed key goes back") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    for (int count = 0; count < 10; ++count) {
        test.run("ls");
    }
    test.screen->scroll(4);
    REQUIRE(test.update());
    CHECK(test.rows().size() == 17);
    CHECK(test.last_row() == "wren@laptop:~$ ls");
    CHECK(test.find_all(".caret").empty());
    test.screen->type("x");
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ x ");
    CHECK(test.find_all(".caret").size() == 1);
}

TEST_CASE("the player corrects the middle of the line, and the caret is on a character") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.screen->type("cat ntes.txt");
    for (int count = 0; count < 7; ++count) {
        test.screen->move(Move::left);
    }
    test.screen->type("o");
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ cat notes.txt");
    REQUIRE(test.find_all(".caret").size() == 1);
    CHECK(test.text_of(test.find_all(".caret")[0]) == "t");
    // The text does not move below the caret.
    const rkui_rect caret = test.box_of(test.find_all(".caret")[0]);
    const rkui_rect before = test.box_of(test.find_all(".command")[0]);
    const rkui_rect after = test.box_of(test.find_all(".command")[1]);
    CHECK(std::abs(caret.x - right_of(before)) < 1.0F);
    CHECK(std::abs(after.x - right_of(caret)) < 1.0F);
    CHECK(std::abs(caret.width - (before.width / 6.0F)) < 1.0F);
}

TEST_CASE("Right, Delete, Home and End change the line that Enter runs") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.screen->type("cat notess.txt");
    for (int count = 0; count < 6; ++count) {
        test.screen->move(Move::left);
    }
    test.screen->move(Move::right);
    test.screen->erase_next();
    test.screen->move(Move::start);
    REQUIRE(test.update());
    CHECK(test.text_of(test.find_all(".caret")[0]) == "c");
    test.screen->move(Move::end);
    test.screen->enter();
    REQUIRE(test.update());
    CHECK(test.rows()[1] == "Things to do");
    CHECK(test.problems.empty());
}

TEST_CASE("Up and Down show the old commands") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("ls");
    test.run("cd music");
    test.screen->older();
    test.screen->older();
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~/music$ ls ");
    test.screen->newer();
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~/music$ cd music ");
}

TEST_CASE("Tab completes a name, and a second Tab lists the names above the prompt") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.screen->type("ca");
    test.screen->complete();
    test.screen->type("mu");
    test.screen->complete();
    REQUIRE(test.update());
    REQUIRE(test.rows().size() == 1);
    CHECK(test.rows()[0] == "wren@laptop:~$ cat music/ ");
    test.screen->complete();
    test.screen->complete();
    REQUIRE(test.update());
    REQUIRE(test.rows().size() == 2);
    CHECK(test.rows()[0] == "night-bus.mp3   old-demo.mp3   rain-on-tin.mp3   songs.txt");
    CHECK(test.rows()[1] == "wren@laptop:~$ cat music/ ");
    REQUIRE(test.find_all(".dim").size() == 1);
    test.screen->type("s");
    test.screen->complete();
    test.screen->enter();
    REQUIRE(test.update());
    CHECK(test.rows()[2] == "Night Bus - 4:29");
}

TEST_CASE("Tab completes the word at the caret, and not the last one") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.screen->type("cat no | grep door");
    for (int count = 0; count < 12; ++count) {
        test.screen->move(Move::left);
    }
    test.screen->complete();
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$ cat notes.txt | grep door");
}

TEST_CASE("Tab works while a slow command runs, and its list is above the progress") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    test.run("scan 203.0.113.41");
    test.screen->type("l");
    test.screen->complete();
    test.screen->complete();
    test.screen->complete();
    REQUIRE(test.update());
    const std::vector<std::string> rows = test.rows();
    REQUIRE(rows.size() == 4);
    CHECK(rows[1] == "loot/   music/");
    CHECK(rows[2].starts_with("[...."));
    CHECK(rows[3] == "ls  ");
}

TEST_CASE("the view does not move while the player reads old rows and a scan ends") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    for (int count = 0; count < 3; ++count) {
        test.run("cat notes.txt");
    }
    test.run("scan 203.0.113.41");
    test.screen->scroll_pages(1);
    REQUIRE(test.update());
    const std::vector<std::string> before = test.rows();
    REQUIRE(before.size() == 17);
    test.pass(4s);
    REQUIRE(test.update());
    CHECK(test.rows() == before);
    test.pass(4s);
    REQUIRE(test.update());
    CHECK(test.rows() == before);
}

TEST_CASE("page down goes back to the prompt after a scan that ended while the player read") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    for (int count = 0; count < 3; ++count) {
        test.run("cat notes.txt");
    }
    test.run("scan 203.0.113.41");
    test.screen->scroll_pages(1);
    test.pass(8s);
    test.screen->scroll_pages(-9);
    REQUIRE(test.update());
    CHECK(test.last_row() == "wren@laptop:~$  ");
    CHECK(test.rows()[15].starts_with("2210"));
}

TEST_CASE("Ctrl+C is a key too: the view goes back to the newest row") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    for (int count = 0; count < 3; ++count) {
        test.run("cat notes.txt");
    }
    test.run("scan 203.0.113.41");
    test.screen->scroll(5);
    test.screen->stop();
    REQUIRE(test.update());
    CHECK(test.rows()[15] == "scan: stopped");
}

TEST_CASE("Enter during a slow command also moves the view back to the newest row") {
    const TestScreen test;
    REQUIRE(test.screen != nullptr);
    for (int count = 0; count < 3; ++count) {
        test.run("cat notes.txt");
    }
    test.run("scan 203.0.113.41");
    REQUIRE(test.update());
    const std::vector<std::string> newest = test.rows();
    test.screen->scroll(5);
    REQUIRE(test.update());
    CHECK(test.rows() != newest);
    test.screen->enter();
    REQUIRE(test.update());
    CHECK(test.rows() == newest);
}

TEST_CASE("a UI that cannot start gives a message") {
    std::vector<std::string> problems;
    rkui_texture_interface textures{};
    // The UI needs all functions of the textures, or none.
    textures.destroy = [](void* /*user_data*/, std::uint64_t /*texture*/) {};
    const auto screen = no_route_home::screen::Screen::create({
        .assets_folder = NO_ROUTE_HOME_ASSETS,
        .textures = textures,
        .mission = no_route_home::mission::first_mission(),
        .texts = no_route_home::test::real_texts(problems),
        .report = no_route_home::test::report_to(problems),
    });
    REQUIRE(!screen);
    CHECK(screen.error() == "The game cannot make its screen.");
}

TEST_CASE("a missing file stops the start, and the message has its name") {
    for (const std::string_view name : {
             "ui/shell.html",
             "ui/shell.css",
             "fonts/IBMPlexMono-Regular.ttf",
             "fonts/IBMPlexMono-SemiBold.ttf",
             "fonts/Barlow-Medium.ttf",
             "fonts/BarlowCondensed-Medium.ttf",
             "fonts/BarlowCondensed-SemiBold.ttf",
         }) {
        const AssetsWithout assets(name);
        const TestScreen test(assets.path());
        CHECK(test.screen == nullptr);
        CHECK(test.error.contains(name.substr(name.find('/'))));
        // A developer also gets the message of the UI library.
        CHECK(!test.problems.empty());
    }
}

// The UI loads a picture only for a graphics card. This one keeps no pixels.
TEST_CASE("a missing picture of the city stops the game, and the message has its name") {
    rkui_texture_interface textures{};
    textures.create = [](void* /*user_data*/, std::uint32_t /*width*/, std::uint32_t /*height*/,
                         rkui_texture_format /*format*/, std::uint64_t* texture) -> rkui_result {
        *texture = 1;
        return RKUI_OK;
    };
    textures.update = [](void* /*user_data*/, std::uint64_t /*texture*/, std::uint32_t /*x*/,
                         std::uint32_t /*y*/, std::uint32_t /*width*/, std::uint32_t /*height*/,
                         const void* /*data*/, std::size_t /*row_pitch*/) {};
    textures.destroy = [](void* /*user_data*/, std::uint64_t /*texture*/) {};
    const TestScreen good(NO_ROUTE_HOME_ASSETS, textures);
    REQUIRE(good.screen != nullptr);
    CHECK(good.update());
    CHECK(good.problems.empty());

    const AssetsWithout assets("ui/city.png");
    const TestScreen test(assets.path(), textures);
    REQUIRE(test.screen != nullptr);
    const auto updated = test.screen->update({.width = 1600.0F, .height = 900.0F}, 0.0F);
    REQUIRE(!updated);
    CHECK(updated.error().contains("ui/city.png"));
}

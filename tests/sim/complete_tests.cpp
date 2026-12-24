// What Tab gives: the possible names, and the text that comes into the line.
#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/simulation.hpp"
#include "test_game.hpp"

#include <string_view>
#include <utility>

using namespace no_route_home::sim;
using namespace no_route_home::test;

TEST_CASE("Tab completes a command, with a space after it") {
    CHECK(tab("l^") == "ls ^ [ls]");
    CHECK(tab("ls^") == "ls ^ [ls]");
    CHECK(tab("  dis^") == "  disconnect ^ [disconnect]");
}

TEST_CASE("with more than one command, Tab completes the common part") {
    CHECK(tab("c^") == "c^ [cat, cd, clear, connect]");
    CHECK(tab("^") ==
          "^ [cat, cd, clear, connect, disconnect, first, get, grep, help, ls, rm, scan, "
          "tasks, wait]");
    CHECK(tab("dance^") == "no name");
    // A command has no folder.
    CHECK(tab("music/l^") == "no name");
    CHECK(tab("help music/l^") == "no name");
}

TEST_CASE("Tab completes a file with a space after it, and a folder with a slash") {
    CHECK(tab("cat to^") == "cat todo.txt ^ [todo.txt]");
    CHECK(tab("cat mu^") == "cat music/^ [music/]");
    CHECK(tab("cat music/^") == "cat music/song.mp3 ^ [song.mp3]");
    CHECK(tab("cat ^") == "cat ^ [bills.txt, music/, my plans/, todo.txt]");
    CHECK(tab("cat x^") == "no name");
}

TEST_CASE("with more than one file, Tab completes the common part") {
    Mission mission = small_mission();
    Folder& home = mission.laptop.root.folders[0].folders[0];
    home.files.push_back({.name = "plan-a.txt", .content = ""});
    home.files.push_back({.name = "plan-b.txt", .content = ""});
    // The first byte of the two last characters is the same.
    home.files.push_back({.name = "caf\u00e9", .content = ""});
    home.files.push_back({.name = "caf\u00e8", .content = ""});
    // The full name of one is the start of the other one.
    home.files.push_back({.name = "old", .content = ""});
    home.files.push_back({.name = "older", .content = ""});
    const Simulation game = start(std::move(mission));
    CHECK(tab(game, "cat p^") == "cat plan-^ [plan-a.txt, plan-b.txt]");
    CHECK(tab(game, "cat c^") == "cat caf^ [caf\u00e8, caf\u00e9]");
    CHECK(tab(game, "cat o^") == "cat old^ [old, older]");
}

TEST_CASE("Tab gives only names that the command can use") {
    CHECK(tab("cd ^") == "cd m^ [music/, my plans/]");
    CHECK(tab("cd t^") == "no name");
    CHECK(tab("ls ^") == "ls m^ [music/, my plans/]");
    CHECK(tab("rm t^") == "rm todo.txt ^ [todo.txt]");
    CHECK(tab("get t^") == "get todo.txt ^ [todo.txt]");
    CHECK(tab("help gr^") == "help grep ^ [grep]");
    for (const std::string_view line : {
             "scan ^",
             "connect ^",
             "disconnect ^",
             "clear ^",
             "dance t^",
             // One word more than the command has.
             "cat todo.txt b^",
             "help ls c^",
         }) {
        CHECK(tab(line) == "no name");
    }
}

TEST_CASE("grep reads a file only after its word, and not after a pipe") {
    CHECK(tab("grep t^") == "no name");
    CHECK(tab("grep milk t^") == "grep milk todo.txt ^ [todo.txt]");
    CHECK(tab("cat todo.txt | grep t^") == "no name");
    CHECK(tab("cat todo.txt | grep milk t^") == "no name");
}

TEST_CASE("after a pipe, Tab gives only the command that can be there") {
    CHECK(tab("cat todo.txt | ^") == "cat todo.txt | grep ^ [grep]");
    CHECK(tab("cat todo.txt|g^") == "cat todo.txt|grep ^ [grep]");
    CHECK(tab("cat todo.txt | l^") == "no name");
    // This sign is in a name.
    CHECK(tab("cat \"a | l^") == "no name");
}

TEST_CASE("Tab follows each form of a path") {
    CHECK(tab("cat /pub/n^") == "cat /pub/news.txt ^ [news.txt]");
    CHECK(tab("cat ~/t^") == "cat ~/todo.txt ^ [todo.txt]");
    CHECK(tab("cat ../ann/./t^") == "cat ../ann/./todo.txt ^ [todo.txt]");
    CHECK(tab("cat nothing/^") == "no name");
    CHECK(tab("cat todo.txt/^") == "no name");
    Simulation game = start();
    game.run("cd music");
    CHECK(tab(game, "cat ^") == "cat song.mp3 ^ [song.mp3]");
}

TEST_CASE("Tab writes a name with spaces or signs in double quotes") {
    CHECK(tab("cd my^") == "cd \"my plans/\"^ [my plans/]");
    CHECK(tab("cat \"my plans/\"^") == "cat \"my plans/best plan.txt\" ^ [best plan.txt]");
    CHECK(tab("cat \"my plans/\"b^") == "cat \"my plans/best plan.txt\" ^ [best plan.txt]");
    Mission mission = small_mission();
    mission.laptop.root.folders[0].folders[0].files.push_back({.name = "x&y", .content = ""});
    CHECK(tab(start(std::move(mission)), "cat x^") == "cat \"x&y\" ^ [x&y]");
}

TEST_CASE("double quotes of the player stay, and are closed only after a full name") {
    CHECK(tab("cd \"my^") == "cd \"my plans/^ [my plans/]");
    CHECK(tab("cat \"my plans/b^") == "cat \"my plans/best plan.txt\" ^ [best plan.txt]");
    CHECK(tab("cat \"m^") == "cat \"m^ [music/, my plans/]");
    CHECK(tab("cat \"to^") == "cat \"todo.txt\" ^ [todo.txt]");
    CHECK(tab("\"l^") == "\"ls\" ^ [ls]");
    // The second double quote is there already.
    CHECK(tab("cat \"my plans/b^\"") == "cat \"my plans/best plan.txt^\" [best plan.txt]");
    CHECK(tab("cat \"m^\"") == "cat \"m^\" [music/, my plans/]");
}

TEST_CASE("in the middle of a line, Tab completes the part before the caret") {
    CHECK(tab("cat to^ | grep milk") == "cat todo.txt^ | grep milk [todo.txt]");
    CHECK(tab("cat to^xyz") == "cat todo.txt ^xyz [todo.txt]");
    CHECK(tab("l^ music") == "ls^ music [ls]");
}

TEST_CASE("Tab does not show a name that the player cannot read") {
    for (const std::string_view line : {
             "cat /home/anna/^",
             "cat /home/anna/d^",
             "cat ../anna/d^",
             "ls /home/anna/p^",
             "ls /home/a^",
             "ls ../a^",
             "ls /^",
             "ls /p^",
             "cat /home/anna/private/../d^",
         }) {
        CHECK(tab(line) == "no name");
    }
}

TEST_CASE("Tab does nothing in a line with a sign that the shell does not have") {
    CHECK(tab("ls; cat t^") == "no name");
    CHECK(tab("cat $t^") == "no name");
    CHECK(tab("ls&^") == "no name");
    CHECK(tab("ls & c^") == "no name");
    CHECK(tab("cat to^ &") == "cat todo.txt^ & [todo.txt]");
}

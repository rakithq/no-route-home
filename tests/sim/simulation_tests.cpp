#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

using namespace no_route_home::sim;

namespace {

Mission small_mission() {
    Mission mission;
    mission.laptop.name = "box";
    mission.laptop.user = "ann";
    mission.laptop.home.folders = {{.name = "music", .folders = {}, .files = {"song.mp3"}}};
    mission.laptop.home.files = {"todo.txt", "bills.txt"};
    return mission;
}

Simulation start(Mission mission = small_mission()) {
    constexpr std::string_view texts = "shell.unknown_command = no command {command}\n"
                                       "shell.extra_word = {command} does not use {word}\n";
    return {std::move(mission), Texts(texts, [](std::string_view) {})};
}

// The line as text, with the first letter of the style before each part, for
// example "p[ann@box:~$ ]c[ls]".
std::string show(const Line& line) {
    constexpr std::string_view letters = "pcndw";
    std::string all;
    for (const Part& part : line) {
        all += letters[static_cast<std::size_t>(part.style)];
        all += "[" + part.text + "]";
    }
    return all;
}

// The new output lines, each with a / at its end.
std::string new_lines(Simulation& game) {
    std::string all;
    for (const Line& line : game.read().new_lines) {
        all += show(line) + "/";
    }
    return all;
}

// The output of one line in a new game.
std::string output_of(std::string_view line) {
    Simulation game = start();
    game.run(line);
    return new_lines(game);
}

} // namespace

TEST_CASE("a new game shows a prompt with the user, the computer and the home folder") {
    Simulation game = start();
    const Reading reading = game.read();
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
    CHECK(reading.new_lines.empty());
}

TEST_CASE("ls shows the files and folders of the home folder in the order of the alphabet") {
    CHECK(output_of("ls") == "p[ann@box:~$ ]c[ls]/n[bills.txt   music/   todo.txt]/");
}

TEST_CASE("ls writes nothing for an empty folder") {
    Mission mission = small_mission();
    mission.laptop.home = {};
    Simulation game = start(std::move(mission));
    game.run("ls");
    CHECK(new_lines(game) == "p[ann@box:~$ ]c[ls]/");
}

TEST_CASE("spaces around a command do not change it, and the shell repeats the line as typed") {
    CHECK(output_of("  ls ") == "p[ann@box:~$ ]c[  ls ]/n[bills.txt   music/   todo.txt]/");
}

TEST_CASE("an unknown command gives a warning with the wrong word") {
    CHECK(output_of("dance") == "p[ann@box:~$ ]c[dance]/w[no command dance]/");
    CHECK(output_of(" dance now") == "p[ann@box:~$ ]c[ dance now]/w[no command dance]/");
    CHECK(output_of("lsx") == "p[ann@box:~$ ]c[lsx]/w[no command lsx]/");
    // The names of the commands use small letters.
    CHECK(output_of("LS") == "p[ann@box:~$ ]c[LS]/w[no command LS]/");
}

TEST_CASE("ls with one more word gives a warning with this word") {
    CHECK(output_of("ls music") == "p[ann@box:~$ ]c[ls music]/w[ls does not use music]/");
    CHECK(output_of("ls music today") ==
          "p[ann@box:~$ ]c[ls music today]/w[ls does not use music]/");
}

TEST_CASE("an empty line shows only the prompt again") {
    CHECK(output_of("") == "p[ann@box:~$ ]c[]/");
    CHECK(output_of("   ") == "p[ann@box:~$ ]c[   ]/");
}

TEST_CASE("each output line is read one time") {
    Simulation game = start();
    game.run("ls");
    game.run("ls");
    CHECK(game.read().new_lines.size() == 4);
    CHECK(game.read().new_lines.empty());
    game.run("");
    CHECK(game.read().new_lines.size() == 1);
}

#include "rakit_test.hpp"
#include "sim/mission.hpp"
#include "sim/output.hpp"
#include "sim/simulation.hpp"
#include "sim/texts.hpp"

#include <algorithm>
#include <cstddef>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace no_route_home::sim;

namespace {

// Ann can read her home folder and /pub, and can write only in her home folder.
Mission small_mission() {
    const Folder music{
        .name = "music",
        .folders = {},
        .files = {{.name = "song.mp3", .content = Kilobytes{12}}},
    };
    const Folder plans{
        .name = "my plans",
        .folders = {},
        .files = {{.name = "best plan.txt", .content = "sleep\n"}},
    };
    const Folder ann{
        .name = "ann",
        .folders = {music, plans},
        .files =
            {
                {.name = "todo.txt", .content = "buy milk\nbuy Milk; $5\n\nsell car"},
                {.name = "bills.txt", .content = ""},
            },
    };
    // The name of this folder starts with the name of the other one.
    const Folder anna{
        .name = "anna",
        .folders = {{.name = "private", .folders = {}, .files = {}}},
        .files = {{.name = "diary.txt", .content = "secret\n"}},
    };
    const Folder pub{
        .name = "pub",
        .folders = {},
        .files = {{.name = "news.txt", .content = "no news\n"}},
    };
    return {
        .laptop =
            {
                .name = "box",
                .address = "192.0.2.1",
                .root =
                    {
                        .name = "",
                        .folders =
                            {
                                {
                                    .name = "home",
                                    .folders =
                                        {ann, anna, {.name = "an", .folders = {}, .files = {}}},
                                    .files = {},
                                },
                                pub,
                            },
                        .files = {},
                    },
                .users =
                    {
                        {
                            .name = "ann",
                            .home = "/home/ann",
                            .can_read = {"/home/ann", "/pub"},
                            .can_write = {"/home/ann"},
                        },
                    },
            },
    };
}

Simulation start(Mission mission = small_mission()) {
    constexpr std::string_view texts = "shell.unknown_command = no command {command}\n"
                                       "shell.extra_word = {command} does not use {word}\n"
                                       "shell.missing_word = {command} needs more: {usage}\n"
                                       "shell.sign = no sign {sign}\n"
                                       "shell.open_quote = open quote\n"
                                       "shell.empty_command = empty command\n"
                                       "shell.no_input = {command} cannot read, {reader} can\n"
                                       "help.example = Such as\n"
                                       "help.about_one = More with\n"
                                       "ls.usage = {command} [FOLDER]\n"
                                       "ls.help = Lists\n"
                                       "ls.more = No folder, no problem\n"
                                       "cat.usage = {command} FILE\n"
                                       "file.no_right_to_delete = {command}: keep {file}\n"
                                       "file.not_a_file = {command}: {file} is a folder\n"
                                       "file.no_text = {command}: {file} has {size} KB\n"
                                       "file.missing = {command}: no {file}\n"
                                       "file.not_a_folder = {command}: {file} is a file\n"
                                       "file.no_right_to_read = {command}: do not read {file}\n";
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

// The lines, each with a / at its end.
std::string show(std::span<const Line> lines) {
    std::string all;
    for (const Line& line : lines) {
        all += show(line) + "/";
    }
    return all;
}

std::string new_lines(Simulation& game) {
    return show(game.read().new_lines);
}

// The output of one line in a new game.
std::string output_of(std::string_view line) {
    Simulation game = start();
    game.run(line);
    return new_lines(game);
}

// The output of the line, without the line itself.
std::string answer(Simulation& game, std::string_view line) {
    game.run(line);
    const std::vector<Line> lines = game.read().new_lines;
    return lines.empty() ? "no line" : show(std::span(lines).subspan(1));
}

// The text of the prompt after the line.
std::string prompt_after(Simulation& game, std::string_view line) {
    game.run(line);
    return game.read().prompt.front().text;
}

} // namespace

TEST_CASE("a new game shows a prompt with the user, the computer and the home folder") {
    Simulation game = start();
    const Reading reading = game.read();
    CHECK(show(reading.prompt) == "p[ann@box:~$ ]");
    CHECK(reading.new_lines.empty());
}

TEST_CASE("ls shows the files and folders of the home folder in the order of the alphabet") {
    CHECK(output_of("ls") == "p[ann@box:~$ ]c[ls]/n[bills.txt   music/   my plans/   todo.txt]/");
}

TEST_CASE("ls writes nothing for an empty folder") {
    Mission mission = small_mission();
    mission.laptop.root.folders[0].folders[0] = {.name = "ann", .folders = {}, .files = {}};
    Simulation game = start(std::move(mission));
    CHECK(answer(game, "ls").empty());
}

TEST_CASE("spaces around a command do not change it, and the shell repeats the line as typed") {
    CHECK(output_of("  ls ") ==
          "p[ann@box:~$ ]c[  ls ]/n[bills.txt   music/   my plans/   todo.txt]/");
}

TEST_CASE("an unknown command gives a warning with the wrong word") {
    CHECK(output_of("dance") == "p[ann@box:~$ ]c[dance]/w[no command dance]/");
    CHECK(output_of(" dance now") == "p[ann@box:~$ ]c[ dance now]/w[no command dance]/");
    CHECK(output_of("lsx") == "p[ann@box:~$ ]c[lsx]/w[no command lsx]/");
    // The names of the commands use small letters.
    CHECK(output_of("LS") == "p[ann@box:~$ ]c[LS]/w[no command LS]/");
}

TEST_CASE("ls shows a different folder, with an absolute or a relative path") {
    Simulation game = start();
    for (const std::string_view path : {
             "music",
             "music/",
             "./music",
             "music/.",
             "music/../music",
             "../ann/music",
             "~/music",
             "/home/ann/music",
             "/home//ann/music/",
             "/../home/ann/music",
             "/pub/../home/ann/music",
         }) {
        CHECK(answer(game, "ls " + std::string(path)) == "n[song.mp3]/");
    }
    CHECK(answer(game, "ls ~") == answer(game, "ls"));
    CHECK(answer(game, "ls /pub") == "n[news.txt]/");
}

TEST_CASE("cd changes the folder, and the prompt shows it") {
    Simulation game = start();
    CHECK(prompt_after(game, "cd music") == "ann@box:~/music$ ");
    CHECK(answer(game, "ls") == "n[song.mp3]/");
    CHECK(prompt_after(game, "cd ..") == "ann@box:~$ ");
    CHECK(prompt_after(game, "cd ../../pub") == "ann@box:/pub$ ");
    CHECK(prompt_after(game, "cd ~/music/.") == "ann@box:~/music$ ");
    CHECK(prompt_after(game, "cd") == "ann@box:~$ ");
}

TEST_CASE("the prompt shows only the home folder and what is in it with ~") {
    Mission mission = small_mission();
    mission.laptop.users.front().can_read = {"/"};
    Simulation game = start(std::move(mission));
    CHECK(prompt_after(game, "cd /home/anna") == "ann@box:/home/anna$ ");
    CHECK(prompt_after(game, "cd /") == "ann@box:/$ ");
    CHECK(answer(game, "ls") == "n[home/   pub/]/");
    CHECK(prompt_after(game, "cd home") == "ann@box:/home$ ");
}

TEST_CASE("cd gives no output") {
    Simulation game = start();
    CHECK(answer(game, "cd music").empty());
}

TEST_CASE("ls and cd refuse a path that is not a folder, and the folder stays") {
    Simulation game = start();
    CHECK(answer(game, "ls nope") == "w[ls: no nope]/");
    CHECK(answer(game, "ls nope/..") == "w[ls: no nope/..]/");
    CHECK(answer(game, "ls Music") == "w[ls: no Music]/");
    CHECK(answer(game, "ls todo.txt") == "w[ls: todo.txt is a file]/");
    CHECK(answer(game, "ls todo.txt/") == "w[ls: todo.txt/ is a file]/");
    CHECK(answer(game, "ls todo.txt/x") == "w[ls: no todo.txt/x]/");
    CHECK(answer(game, "cd nope") == "w[cd: no nope]/");
    CHECK(answer(game, "cd todo.txt") == "w[cd: todo.txt is a file]/");
    // Only ~ alone is the home folder.
    CHECK(answer(game, "cd ~ann") == "w[cd: no ~ann]/");
    CHECK(prompt_after(game, "") == "ann@box:~$ ");
}

TEST_CASE("ls and cd need the right to read the folder") {
    Simulation game = start();
    CHECK(answer(game, "ls /home/anna") == "w[ls: do not read /home/anna]/");
    CHECK(answer(game, "ls ..") == "w[ls: do not read ..]/");
    CHECK(answer(game, "ls /") == "w[ls: do not read /]/");
    CHECK(answer(game, "cd /home/anna") == "w[cd: do not read /home/anna]/");
    CHECK(prompt_after(game, "") == "ann@box:~$ ");
}

TEST_CASE("a message does not tell what is in a folder without the right to read") {
    Simulation game = start();
    for (const std::string_view path : {"diary.txt", "diary.txt/", "nope"}) {
        const std::string full = "/home/anna/" + std::string(path);
        CHECK(answer(game, "ls " + full) == "w[ls: do not read " + full + "]/");
    }
    // Two of these folders do not exist: bob and nope.
    for (const std::string_view path : {
             "/home/an/../ann",
             "/home/anna/../ann",
             "/home/bob/../ann",
             "/home/anna/private/../../ann",
             "/home/anna/nope/../../ann",
         }) {
        const std::string full(path);
        CHECK(answer(game, "ls " + full) == "w[ls: do not read " + full + "]/");
    }
}

TEST_CASE("ls and cd with too many words give a warning with the first one") {
    Simulation game = start();
    CHECK(answer(game, "ls music today now") == "w[ls does not use today]/");
    CHECK(answer(game, "cd music today") == "w[cd does not use today]/");
    CHECK(prompt_after(game, "") == "ann@box:~$ ");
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

TEST_CASE("cat shows each line of a file, also an empty one") {
    Simulation game = start();
    CHECK(answer(game, "cat todo.txt") == "n[buy milk]/n[buy Milk; $5]/n[]/n[sell car]/");
    // The end of the last line is not a new line.
    CHECK(answer(game, "cat /pub/news.txt") == "n[no news]/");
    CHECK(answer(game, "cat bills.txt").empty());
}

TEST_CASE("cat and grep give a message for a path that is not a file with text") {
    Simulation game = start();
    CHECK(answer(game, "cat nope") == "w[cat: no nope]/");
    CHECK(answer(game, "cat todo.txt/") == "w[cat: todo.txt/ is a file]/");
    CHECK(answer(game, "cat todo.txt/x") == "w[cat: no todo.txt/x]/");
    CHECK(answer(game, "cat music") == "w[cat: music is a folder]/");
    CHECK(answer(game, "cat music/song.mp3") == "w[cat: music/song.mp3 has 12 KB]/");
    CHECK(answer(game, "cat /home/anna/diary.txt") == "w[cat: do not read /home/anna/diary.txt]/");
    CHECK(answer(game, "grep x nope") == "w[grep: no nope]/");
    CHECK(answer(game, "grep x music") == "w[grep: music is a folder]/");
    CHECK(answer(game, "grep x music/song.mp3") == "w[grep: music/song.mp3 has 12 KB]/");
    CHECK(answer(game, "grep s /home/anna/diary.txt") ==
          "w[grep: do not read /home/anna/diary.txt]/");
}

TEST_CASE("grep shows the lines of a file that contain the word") {
    Simulation game = start();
    CHECK(answer(game, "grep buy todo.txt") == "n[buy milk]/n[buy Milk; $5]/");
    CHECK(answer(game, "grep ar todo.txt") == "n[sell car]/");
    // Large and small letters are different.
    CHECK(answer(game, "grep Milk todo.txt") == "n[buy Milk; $5]/");
    CHECK(answer(game, "grep tea todo.txt").empty());
}

TEST_CASE("cat and grep with missing or too many words give a warning") {
    Simulation game = start();
    CHECK(answer(game, "cat") == "w[cat needs more: cat FILE]/");
    CHECK(answer(game, "cat todo.txt bills.txt") == "w[cat does not use bills.txt]/");
    CHECK(answer(game, "grep") == "w[grep needs more: grep.usage]/");
    // Without a file, grep needs the output of a command.
    CHECK(answer(game, "grep buy") == "w[grep needs more: grep.usage]/");
    CHECK(answer(game, "grep buy todo.txt bills.txt") == "w[grep does not use bills.txt]/");
}

TEST_CASE("double quotes keep spaces and signs") {
    Simulation game = start();
    CHECK(answer(game, "cat \"my plans/best plan.txt\"") == "n[sleep]/");
    CHECK(answer(game, "cat my\" \"plans/\"best plan\".txt") == "n[sleep]/");
    CHECK(answer(game, "grep \"Milk; $5\" todo.txt") == "n[buy Milk; $5]/");
    CHECK(answer(game, "cat todo.txt | grep \"|\"").empty());
    CHECK(answer(game, "\"ls\" music") == "n[song.mp3]/");
}

TEST_CASE("empty double quotes are a word") {
    Simulation game = start();
    CHECK(answer(game, "cat \"\"") == "w[cat: no ]/");
    CHECK(answer(game, "grep \"\" /pub/news.txt") == "n[no news]/");
    CHECK(answer(game, "\"\"") == "w[no command ]/");
}

TEST_CASE("double quotes with no end give a warning") {
    CHECK(output_of("cat \"todo.txt") == "p[ann@box:~$ ]c[cat \"todo.txt]/w[open quote]/");
    CHECK(output_of("ls \"") == "p[ann@box:~$ ]c[ls \"]/w[open quote]/");
}

TEST_CASE("each sign that the shell does not have gives a warning with its name") {
    Simulation game = start();
    for (const char sign : std::string_view("*?[]{}()<>;&$`'\\!#")) {
        const std::string name(1, sign);
        const std::string warning = "w[no sign " + name + "]/";
        CHECK(answer(game, "ls " + name) == warning);
        CHECK(answer(game, "ls music" + name) == warning);
        CHECK(answer(game, name) == warning);
        // Nothing of the line runs.
        CHECK(answer(game, "cd music " + name) == warning);
        CHECK(prompt_after(game, "") == "ann@box:~$ ");
    }
    CHECK(answer(game, "ls > x ; cd") == "w[no sign >]/");
}

TEST_CASE("| sends the output of a command to grep") {
    Simulation game = start();
    CHECK(answer(game, "cat todo.txt | grep buy") == "n[buy milk]/n[buy Milk; $5]/");
    CHECK(answer(game, "cat todo.txt|grep buy|grep Milk") == "n[buy Milk; $5]/");
    CHECK(answer(game, "grep buy todo.txt | grep Milk") == "n[buy Milk; $5]/");
    CHECK(answer(game, "cat todo.txt | grep tea").empty());
}

TEST_CASE("in a pipe, ls writes one name in each line") {
    Simulation game = start();
    CHECK(answer(game, "ls | grep l") == "n[bills.txt]/n[my plans/]/");
    CHECK(answer(game, "ls | grep \"\"") == "n[bills.txt]/n[music/]/n[my plans/]/n[todo.txt]/");
}

TEST_CASE("only grep can be after |, and then nothing of the line runs") {
    Simulation game = start();
    CHECK(answer(game, "ls | cat") == "w[cat cannot read, grep can]/");
    CHECK(answer(game, "cd music | ls") == "w[ls cannot read, grep can]/");
    CHECK(answer(game, "cd music | dance") == "w[no command dance]/");
    CHECK(answer(game, "cd music | grep") == "w[grep needs more: grep.usage]/");
    CHECK(answer(game, "cd music | grep x todo.txt") == "w[grep does not use todo.txt]/");
    CHECK(prompt_after(game, "") == "ann@box:~$ ");
}

TEST_CASE("| needs a command on each side") {
    Simulation game = start();
    for (const std::string_view line : {"|", "ls |", "| grep x", "ls || grep x", "ls | | grep x"}) {
        CHECK(answer(game, line) == "w[empty command]/");
    }
}

TEST_CASE("when a command in a pipe fails, only its message shows") {
    Simulation game = start();
    CHECK(answer(game, "cat nope | grep nope") == "w[cat: no nope]/");
}

TEST_CASE("rm deletes one file") {
    Simulation game = start();
    CHECK(answer(game, "rm bills.txt").empty());
    CHECK(answer(game, "ls") == "n[music/   my plans/   todo.txt]/");
    CHECK(answer(game, "cat bills.txt") == "w[cat: no bills.txt]/");
    // A file with only a size, in a different folder.
    CHECK(answer(game, "rm music/song.mp3").empty());
    CHECK(answer(game, "ls music").empty());
}

TEST_CASE("rm refuses a folder, and a path that leads to nothing") {
    Simulation game = start();
    CHECK(answer(game, "rm music") == "w[rm: music is a folder]/");
    CHECK(answer(game, "rm nope") == "w[rm: no nope]/");
    CHECK(answer(game, "rm") == "w[rm needs more: rm.usage]/");
    CHECK(answer(game, "rm todo.txt bills.txt") == "w[rm does not use bills.txt]/");
    CHECK(answer(game, "ls") == "n[bills.txt   music/   my plans/   todo.txt]/");
}

TEST_CASE("rm without the right to write in the folder changes nothing") {
    Simulation game = start();
    CHECK(answer(game, "rm /pub/news.txt") == "w[rm: keep /pub/news.txt]/");
    CHECK(answer(game, "ls /pub") == "n[news.txt]/");
}

TEST_CASE("rm needs the right to read the folder too") {
    Mission mission = small_mission();
    mission.laptop.users.front().can_write = {"/"};
    Simulation game = start(std::move(mission));
    CHECK(answer(game, "rm /home/anna/diary.txt") == "w[rm: do not read /home/anna/diary.txt]/");
    CHECK(answer(game, "rm /pub/news.txt").empty());
}

TEST_CASE("help lists each command in one line, and tells how to learn more") {
    Simulation game = start();
    CHECK(answer(game, "help") == "c[help    ]n[help.help]/"
                                  "c[ls      ]n[Lists]/"
                                  "c[cd      ]n[cd.help]/"
                                  "c[cat     ]n[cat.help]/"
                                  "c[grep    ]n[grep.help]/"
                                  "c[rm      ]n[rm.help]/"
                                  "c[clear   ]n[clear.help]/"
                                  "d[More with ]c[help ls]/");
}

TEST_CASE("help with a command shows how to use it, with an example") {
    Simulation game = start();
    CHECK(answer(game, "help ls") ==
          "c[ls [FOLDER]]/n[Lists]/n[No folder, no problem]/d[Such as ]c[ls music]/");
}

TEST_CASE("help with a wrong command or too many words gives a warning") {
    Simulation game = start();
    CHECK(answer(game, "help dance") == "w[no command dance]/");
    CHECK(answer(game, "help ls cd") == "w[help does not use cd]/");
}

TEST_CASE("grep can search the help, and the lines keep their styles") {
    Simulation game = start();
    CHECK(answer(game, "help | grep Lists") == "c[ls      ]n[Lists]/");
    // The word can start in one part and end in the next one.
    CHECK(answer(game, "help | grep \" Li\"") == "c[ls      ]n[Lists]/");
}

TEST_CASE("clear removes all lines before it, also the ones that nobody read") {
    Simulation game = start();
    CHECK(!game.read().cleared);
    game.run("ls");
    game.run("clear");
    game.run("cd music");
    const Reading reading = game.read();
    CHECK(reading.cleared);
    CHECK(show(reading.new_lines) == "p[ann@box:~$ ]c[cd music]/");
    CHECK(!game.read().cleared);
}

TEST_CASE("clear with one more word gives a warning and clears nothing") {
    Simulation game = start();
    CHECK(answer(game, "clear all") == "w[clear does not use all]/");
    CHECK(!game.read().cleared);
}

TEST_CASE("10,000 random lines do not stop the game, and no line has too many parts") {
    const std::vector<std::string_view> pieces{
        "help ",       "ls ",        "cd ",      "cat ",
        "grep ",       "rm ",        "clear",    "dance ",
        " ",           "|",          " | grep ", "\"",
        "\"\"",        "music",      "todo.txt", "music/song.mp3",
        "my plans",    "~",          "/",        "..",
        ".",           "/home/anna", "/pub",     "news.txt",
        "e",           "$",          "&",        "\xC3\xA9\xFF",
        {"\0\n\t", 3},
    };
    // NOLINTNEXTLINE(bugprone-random-generator-seed): each run needs the same numbers.
    std::mt19937 random(2005);
    Simulation game = start();
    std::size_t most_parts = 0;
    std::size_t answers = 0;
    for (int count = 0; count < 10'000; ++count) {
        // A new game after each 100 lines, because rm deletes the files.
        if (count % 100 == 0) {
            game = start();
        }
        // Each line starts with a command, so that many of them do something.
        std::string line(pieces[random() % 8]);
        for (std::size_t left = random() % 6; left > 0; --left) {
            line += pieces[random() % pieces.size()];
        }
        game.run(line);
        const Reading reading = game.read();
        for (const Line& output : reading.new_lines) {
            most_parts = std::max(most_parts, output.size());
            if (output.front().style == Style::normal) {
                ++answers;
            }
        }
    }
    CHECK(most_parts <= max_parts);
    // Some of the lines are correct commands.
    CHECK(answers > 200);
    game.run("cd");
    CHECK(show(game.read().prompt) == "p[ann@box:~$ ]");
}

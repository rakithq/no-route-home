#include "command_line/command_line.hpp"
#include "rakit_test.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using no_route_home::command_line::CommandLine;
using no_route_home::command_line::Line;
using no_route_home::command_line::Move;
using no_route_home::command_line::Part;
using no_route_home::command_line::Size;

namespace {

constexpr int prompt = 1;
constexpr int typed = 2;
constexpr int normal = 3;
constexpr int caret = 4;
constexpr int names = 5;

CommandLine with_prompt(Size size = {.columns = 20, .rows = 5}) {
    CommandLine line(size, {.typed = typed, .caret = caret, .names = names});
    line.set_prompt({{.text = "$ ", .style = prompt}});
    return line;
}

void print(CommandLine& line, std::string_view text) {
    line.print({{.text = std::string(text), .style = normal}});
}

// The rows of the view, each with a / at its end. A part is its style and its
// text, for example 1[$ ].
std::string view(const CommandLine& line) {
    std::string all;
    for (const Line& row : line.view()) {
        for (const Part& part : row) {
            all += std::to_string(part.style) + "[" + part.text + "]";
        }
        all += '/';
    }
    return all;
}

// The typed text with a | at the place of the caret.
std::string typed_in(const CommandLine& line) {
    std::string text = line.typed();
    return text.insert(line.caret(), "|");
}

// Types and enters each of the commands.
void enter_all(CommandLine& line, const std::vector<std::string>& commands) {
    for (const std::string& command : commands) {
        line.type(command);
        CHECK(line.enter() == command);
    }
}

} // namespace

TEST_CASE("typed text comes after the prompt, and the caret after the text") {
    CommandLine line = with_prompt();
    CHECK(view(line) == "1[$ ]4[ ]/");
    line.type("l");
    line.type("s");
    CHECK(view(line) == "1[$ ]2[ls]4[ ]/");
}

TEST_CASE("the caret moves over one character, and stops at the start and at the end") {
    CommandLine line = with_prompt();
    line.type("a\u00e9b");
    CHECK(typed_in(line) == "a\u00e9b|");
    line.move(Move::right);
    CHECK(typed_in(line) == "a\u00e9b|");
    line.move(Move::left);
    CHECK(typed_in(line) == "a\u00e9|b");
    line.move(Move::left);
    CHECK(typed_in(line) == "a|\u00e9b");
    line.move(Move::right);
    CHECK(typed_in(line) == "a\u00e9|b");
    line.move(Move::start);
    CHECK(typed_in(line) == "|a\u00e9b");
    line.move(Move::left);
    CHECK(typed_in(line) == "|a\u00e9b");
    line.move(Move::end);
    CHECK(typed_in(line) == "a\u00e9b|");
}

TEST_CASE("the caret is on the character after it") {
    CommandLine line = with_prompt();
    line.type("a\u00e9b");
    line.move(Move::left);
    CHECK(view(line) == "1[$ ]2[a\u00e9]4[b]/");
    line.move(Move::left);
    CHECK(view(line) == "1[$ ]2[a]4[\u00e9]2[b]/");
    line.move(Move::start);
    CHECK(view(line) == "1[$ ]4[a]2[\u00e9b]/");
}

TEST_CASE("typed text goes in at the caret") {
    CommandLine line = with_prompt();
    line.type("ct");
    line.move(Move::left);
    line.type("a");
    CHECK(typed_in(line) == "ca|t");
    line.type("\u20ac");
    CHECK(typed_in(line) == "ca\u20ac|t");
}

TEST_CASE("erase deletes the character before the caret, also one with more than one byte") {
    CommandLine line = with_prompt();
    line.type("a\u00e9\u20acb");
    line.move(Move::left);
    line.erase();
    CHECK(typed_in(line) == "a\u00e9|b");
    line.erase();
    CHECK(typed_in(line) == "a|b");
    line.erase();
    line.erase();
    CHECK(typed_in(line) == "|b");
}

TEST_CASE("erase_next deletes the character at the caret, also one with more than one byte") {
    CommandLine line = with_prompt();
    line.type("a\u20acbc");
    line.move(Move::start);
    line.move(Move::right);
    line.erase_next();
    CHECK(typed_in(line) == "a|bc");
    line.erase_next();
    line.erase_next();
    CHECK(typed_in(line) == "a|");
    line.erase_next();
    CHECK(typed_in(line) == "a|");
}

TEST_CASE("enter gives the full text from each place of the caret, and starts an empty line") {
    CommandLine line = with_prompt();
    line.type("ls");
    line.move(Move::start);
    CHECK(line.enter() == "ls");
    CHECK(view(line) == "1[$ ]4[ ]/");
    CHECK(line.enter().empty());
    line.type("cd");
    CHECK(typed_in(line) == "cd|");
}

TEST_CASE("older and newer go through the old commands") {
    CommandLine line = with_prompt();
    line.older();
    line.newer();
    CHECK(typed_in(line) == "|");
    enter_all(line, {"one", "two", "three"});
    line.older();
    CHECK(typed_in(line) == "three|");
    line.older();
    line.older();
    CHECK(typed_in(line) == "one|");
    // The oldest one.
    line.older();
    CHECK(typed_in(line) == "one|");
    line.newer();
    CHECK(typed_in(line) == "two|");
    line.newer();
    line.newer();
    CHECK(typed_in(line) == "|");
    line.newer();
    CHECK(typed_in(line) == "|");
}

TEST_CASE("the new line comes back after the old commands, with the caret at its end") {
    CommandLine line = with_prompt();
    enter_all(line, {"one", "two"});
    line.type("new");
    line.move(Move::start);
    line.older();
    line.older();
    CHECK(typed_in(line) == "one|");
    line.newer();
    line.newer();
    CHECK(typed_in(line) == "new|");
    line.newer();
    CHECK(typed_in(line) == "new|");
}

TEST_CASE("an old command that the player changes is a new command, and the old one stays") {
    CommandLine line = with_prompt();
    enter_all(line, {"one", "two"});
    line.older();
    line.older();
    line.type("s");
    CHECK(line.enter() == "ones");
    line.older();
    CHECK(typed_in(line) == "ones|");
    line.older();
    CHECK(typed_in(line) == "two|");
    line.older();
    CHECK(typed_in(line) == "one|");
}

TEST_CASE("the old commands have no empty line, and no command two times one after the other") {
    CommandLine line = with_prompt();
    enter_all(line, {"one", "two", "two", "", "  ", "two", "one"});
    for (const char* const command : {"one|", "two|", "one|", "one|"}) {
        line.older();
        CHECK(typed_in(line) == command);
    }
}

TEST_CASE("the last 200 commands stay, also after clear") {
    CommandLine line = with_prompt();
    for (int number = 0; number < 201; ++number) {
        enter_all(line, {std::to_string(number)});
    }
    line.clear();
    for (int count = 0; count < 199; ++count) {
        line.older();
    }
    CHECK(typed_in(line) == "2|");
    line.older();
    CHECK(typed_in(line) == "1|");
    line.older();
    CHECK(typed_in(line) == "1|");
}

TEST_CASE("complete puts the text in the place of the word before the caret") {
    CommandLine line = with_prompt();
    line.type("cat no | grep x");
    for (int count = 0; count < 9; ++count) {
        line.move(Move::left);
    }
    CHECK(typed_in(line) == "cat no| | grep x");
    line.complete(4, "notes.txt", std::vector<std::string>{"notes.txt"});
    CHECK(typed_in(line) == "cat notes.txt| | grep x");
    // No row for the only name.
    line.complete(4, "notes.txt", std::vector<std::string>{"notes.txt"});
    CHECK(line.view().size() == 2);
}

TEST_CASE("complete without names changes nothing") {
    CommandLine line = with_prompt();
    line.type("cat x");
    line.complete(4, "", {});
    line.complete(4, "", {});
    CHECK(view(line) == "1[$ ]2[cat x]4[ ]/");
}

TEST_CASE("the second complete one after the other lists the names") {
    const std::vector<std::string> two{"notes.txt", "north/"};
    CommandLine line = with_prompt({.columns = 30, .rows = 5});
    line.type("cat n");
    line.complete(4, "no", two);
    CHECK(view(line) == "1[$ ]2[cat no]4[ ]/");
    line.complete(4, "no", two);
    CHECK(view(line) == "5[notes.txt   north/]/1[$ ]2[cat no]4[ ]/");
}

TEST_CASE("each other key between two times complete stops the list") {
    const std::vector<std::string> two{"xa", "xb"};
    const auto keys = {
        +[](CommandLine& line) { line.type("y"); },
        +[](CommandLine& line) { line.erase(); },
        +[](CommandLine& line) { line.erase_next(); },
        +[](CommandLine& line) { line.move(Move::left); },
        +[](CommandLine& line) { line.older(); },
        +[](CommandLine& line) { line.newer(); },
        +[](CommandLine& line) { static_cast<void>(line.enter()); },
        +[](CommandLine& line) { line.complete(0, "x", std::vector<std::string>{"x"}); },
        +[](CommandLine& line) { line.scroll(1); },
        +[](CommandLine& line) { line.show_newest(); },
        +[](CommandLine& line) { line.complete(0, "", {}); },
    };
    for (const auto key : keys) {
        CommandLine line = with_prompt();
        line.type("x");
        line.complete(0, "x", two);
        key(line);
        line.complete(0, "x", two);
        CHECK(line.view().size() == 1);
        line.complete(0, "x", two);
        CHECK(line.view().size() == 2);
    }
}

TEST_CASE("the list of names does not divide a name at the end of a row") {
    const std::vector<std::string> many{"abc", "defg", "hi", "a-very-long-name", "\u00e9\u00e9"};
    CommandLine line = with_prompt({.columns = 12, .rows = 9});
    line.complete(0, "", many);
    line.complete(0, "", many);
    // Only a name that is longer than a row goes on in the next one.
    CHECK(view(line) == "5[abc   defg]/5[hi]/5[a-very-long-]/5[name]/5[\u00e9\u00e9]/1[$ ]4[ ]/");
}

TEST_CASE("names that fill a row exactly stay in one row") {
    for (const auto& two :
         {std::vector<std::string>{"abcd", "efghi"}, {"\u00e9\u00e9\u00e9\u00e9\u00e9", "abcd"}}) {
        CommandLine line = with_prompt({.columns = 12, .rows = 9});
        line.complete(0, "", two);
        line.complete(0, "", two);
        CHECK(view(line) == "5[" + two[0] + "   " + two[1] + "]/1[$ ]4[ ]/");
    }
}

TEST_CASE("the output is above the prompt, with the oldest line at the top") {
    CommandLine line = with_prompt();
    print(line, "one");
    line.print({});
    line.print({{.text = "a", .style = normal}, {.text = "b", .style = prompt}});
    CHECK(view(line) == "3[one]//3[a]1[b]/1[$ ]4[ ]/");
}

TEST_CASE("a full screen shows the newest rows") {
    for (const std::size_t rows : {3U, 1U}) {
        CommandLine line = with_prompt({.columns = 20, .rows = rows});
        for (const char* const text : {"one", "two", "three"}) {
            print(line, text);
        }
        CHECK(view(line) == (rows == 3 ? "3[two]/3[three]/1[$ ]4[ ]/" : "1[$ ]4[ ]/"));
    }
}

TEST_CASE("a long line continues in the next row and keeps its styles") {
    const Line text{{.text = "abc", .style = normal}, {.text = "defghij", .style = prompt}};
    CommandLine line = with_prompt({.columns = 4, .rows = 9});
    line.print(text);
    CHECK(view(line) == "3[abc]1[d]/1[efgh]/1[ij]/1[$ ]4[ ]/");
    // The top of the screen can be in the middle of a line.
    CommandLine low = with_prompt({.columns = 4, .rows = 2});
    low.print(text);
    CHECK(view(low) == "1[ij]/1[$ ]4[ ]/");
}

TEST_CASE("an output line that fills its row adds no empty row") {
    CommandLine line = with_prompt({.columns = 4, .rows = 9});
    print(line, "abcd");
    CHECK(view(line) == "3[abcd]/1[$ ]4[ ]/");
}

TEST_CASE("a character with more than one byte takes one cell") {
    CommandLine line = with_prompt({.columns = 4, .rows = 9});
    print(line, "\u00e9\u00e9\u00e9\u00e9\u00e9");
    CHECK(view(line) == "3[\u00e9\u00e9\u00e9\u00e9]/3[\u00e9]/1[$ ]4[ ]/");
}

TEST_CASE("the caret goes to the next row when the typed text fills its row") {
    CommandLine line = with_prompt({.columns = 4, .rows = 9});
    line.type("a");
    CHECK(view(line) == "1[$ ]2[a]4[ ]/");
    line.type("b");
    CHECK(view(line) == "1[$ ]2[ab]/4[ ]/");
    line.type("c");
    CHECK(view(line) == "1[$ ]2[ab]/2[c]4[ ]/");
    line.move(Move::left);
    CHECK(view(line) == "1[$ ]2[ab]/4[c]/");
    line.move(Move::left);
    CHECK(view(line) == "1[$ ]2[a]4[b]/2[c]/");
}

TEST_CASE("the caret stays in the view when the typed text is longer than the screen") {
    CommandLine line = with_prompt({.columns = 4, .rows = 2});
    print(line, "old");
    line.type("abcdefghij");
    CHECK(view(line) == "2[ghij]/4[ ]/");
    line.move(Move::start);
    CHECK(view(line) == "1[$ ]4[a]2[b]/2[cdef]/");
    // The player can still see the end, and the view does not jump back by itself.
    line.scroll(-1);
    line.set_progress({});
    CHECK(view(line) == "2[cdef]/2[ghij]/");
    line.move(Move::right);
    CHECK(view(line) == "1[$ ]2[a]4[b]/2[cdef]/");
}

TEST_CASE("the progress is between the output and the prompt, and an empty one takes no row") {
    CommandLine line = with_prompt({.columns = 20, .rows = 3});
    print(line, "old");
    line.set_progress({{.text = "10 %", .style = normal}});
    line.set_prompt({});
    line.type("ls");
    CHECK(view(line) == "3[old]/3[10 %]/2[ls]4[ ]/");
    // It changes in its place.
    line.set_progress({{.text = "20 %", .style = normal}});
    CHECK(view(line) == "3[old]/3[20 %]/2[ls]4[ ]/");
    print(line, "new");
    CHECK(view(line) == "3[new]/3[20 %]/2[ls]4[ ]/");
    line.set_progress({});
    CHECK(view(line) == "3[old]/3[new]/2[ls]4[ ]/");
}

TEST_CASE("clear removes the output, and the prompt and the typed text stay") {
    CommandLine line = with_prompt();
    print(line, "one");
    line.type("l");
    line.clear();
    CHECK(view(line) == "1[$ ]2[l]4[ ]/");
    line.scroll(9);
    CHECK(view(line) == "1[$ ]2[l]4[ ]/");
    print(line, "two");
    CHECK(view(line) == "3[two]/1[$ ]2[l]4[ ]/");
}

TEST_CASE("start_again removes the output and the typed text, and the old commands stay") {
    CommandLine line = with_prompt();
    enter_all(line, {"ls", "cat a"});
    for (int count = 0; count < 9; ++count) {
        print(line, "output");
    }
    line.older();
    line.older();
    line.type("x");
    line.scroll(2);
    line.start_again();
    CHECK(view(line) == "1[$ ]4[ ]/");
    line.newer();
    CHECK(typed_in(line) == "|");
    line.older();
    CHECK(typed_in(line) == "cat a|");
    line.newer();
    CHECK(typed_in(line) == "|");
}

TEST_CASE("scroll shows older rows, and stops at the oldest and at the newest one") {
    CommandLine line = with_prompt({.columns = 20, .rows = 3});
    for (const char* text : {"a", "b", "c", "d"}) {
        print(line, text);
    }
    CHECK(view(line) == "3[c]/3[d]/1[$ ]4[ ]/");
    line.scroll(1);
    CHECK(view(line) == "3[b]/3[c]/3[d]/");
    line.scroll(9);
    CHECK(view(line) == "3[a]/3[b]/3[c]/");
    line.scroll(-1);
    CHECK(view(line) == "3[b]/3[c]/3[d]/");
    line.scroll(-9);
    CHECK(view(line) == "3[c]/3[d]/1[$ ]4[ ]/");
}

TEST_CASE("a page keeps one row of the page before") {
    CommandLine line = with_prompt({.columns = 20, .rows = 3});
    for (const char* text : {"a", "b", "c", "d", "e", "f"}) {
        print(line, text);
    }
    CHECK(view(line) == "3[e]/3[f]/1[$ ]4[ ]/");
    line.scroll_pages(1);
    CHECK(view(line) == "3[c]/3[d]/3[e]/");
    line.scroll_pages(1);
    CHECK(view(line) == "3[a]/3[b]/3[c]/");
    line.scroll_pages(-1);
    CHECK(view(line) == "3[c]/3[d]/3[e]/");
}

TEST_CASE("a screen with one row also has pages") {
    CommandLine line = with_prompt({.columns = 20, .rows = 1});
    print(line, "a");
    line.scroll_pages(1);
    CHECK(view(line) == "3[a]/");
}

TEST_CASE("scroll goes through the rows of a long line") {
    CommandLine line = with_prompt({.columns = 4, .rows = 2});
    print(line, "abcdefgh");
    line.type("xyz");
    CHECK(view(line) == "1[$ ]2[xy]/2[z]4[ ]/");
    line.scroll(1);
    CHECK(view(line) == "3[efgh]/1[$ ]2[xy]/");
    line.scroll(9);
    CHECK(view(line) == "3[abcd]/3[efgh]/");
}

TEST_CASE("scroll counts an empty line and the progress as one row") {
    CommandLine line = with_prompt({.columns = 20, .rows = 2});
    print(line, "a");
    line.print({});
    print(line, "");
    line.set_progress({{.text = "10 %", .style = normal}});
    line.scroll(9);
    CHECK(view(line) == "3[a]//");
    line.scroll(-2);
    CHECK(view(line) == "/3[10 %]/");
}

TEST_CASE("with few rows, there is nothing to scroll") {
    CommandLine line = with_prompt({.columns = 20, .rows = 3});
    print(line, "a");
    line.scroll(1);
    CHECK(view(line) == "3[a]/1[$ ]4[ ]/");
}

TEST_CASE("new output does not move the view while the player reads older rows") {
    CommandLine line = with_prompt({.columns = 4, .rows = 2});
    for (const char* text : {"a", "b", "c"}) {
        print(line, text);
    }
    line.scroll(1);
    CHECK(view(line) == "3[b]/3[c]/");
    print(line, "a long line");
    CHECK(view(line) == "3[b]/3[c]/");
    // Also a slow command that starts and ends does not move it.
    line.set_progress({{.text = "10 %", .style = normal}});
    line.set_prompt({});
    CHECK(view(line) == "3[b]/3[c]/");
    line.set_progress({});
    CHECK(view(line) == "3[b]/3[c]/");
    // Back at the newest row, the view goes with the output again.
    line.scroll(-9);
    print(line, "d");
    CHECK(view(line) == "3[d]/4[ ]/");
}

// For example at the end of a slow command with no output.
TEST_CASE("the view goes with the output again when there is nothing below it any more") {
    CommandLine line = with_prompt({.columns = 20, .rows = 2});
    print(line, "a");
    print(line, "b");
    line.set_progress({{.text = "10 %", .style = normal}});
    line.scroll(1);
    CHECK(view(line) == "3[b]/3[10 %]/");
    line.set_progress({});
    CHECK(view(line) == "3[b]/1[$ ]4[ ]/");
    print(line, "c");
    CHECK(view(line) == "3[c]/1[$ ]4[ ]/");
}

TEST_CASE(
    "a shorter prompt leaves no empty rows below it, and the view goes with the output again") {
    CommandLine line = with_prompt({.columns = 4, .rows = 2});
    line.set_prompt({{.text = "a long one$ ", .style = prompt}});
    print(line, "a");
    print(line, "b");
    line.scroll(1);
    line.set_prompt({{.text = "$ ", .style = prompt}});
    CHECK(view(line) == "3[b]/1[$ ]4[ ]/");
    print(line, "c");
    CHECK(view(line) == "3[c]/1[$ ]4[ ]/");
}

TEST_CASE("each key for the line moves the view back to the newest row") {
    const auto keys = {
        +[](CommandLine& line) { line.type("x"); },
        +[](CommandLine& line) { line.erase(); },
        +[](CommandLine& line) { line.erase_next(); },
        +[](CommandLine& line) { line.move(Move::left); },
        +[](CommandLine& line) { line.older(); },
        +[](CommandLine& line) { line.newer(); },
        +[](CommandLine& line) { static_cast<void>(line.enter()); },
        +[](CommandLine& line) { line.complete(0, "", {}); },
        +[](CommandLine& line) { line.show_newest(); },
        +[](CommandLine& line) { line.clear(); },
    };
    for (const auto key : keys) {
        CommandLine line = with_prompt({.columns = 20, .rows = 2});
        for (const char* text : {"a", "b", "c", "d"}) {
            print(line, text);
        }
        line.scroll(2);
        CHECK(view(line) == "3[b]/3[c]/");
        key(line);
        CHECK(view(line).contains("1[$ ]"));
        print(line, "e");
        CHECK(view(line).contains("3[e]/1[$ ]"));
    }
}

TEST_CASE("the last 2000 output lines stay") {
    CommandLine line = with_prompt({.columns = 4, .rows = 2});
    print(line, "a long line");
    for (int number = 1; number <= 2000; ++number) {
        print(line, std::to_string(number));
    }
    line.scroll(9999);
    CHECK(view(line) == "3[1]/3[2]/");
    line.scroll(-1);
    CHECK(view(line) == "3[2]/3[3]/");
    // The rows in the view stay there until they are the oldest ones.
    print(line, "2001");
    CHECK(view(line) == "3[2]/3[3]/");
    print(line, "2002");
    CHECK(view(line) == "3[3]/3[4]/");
    line.scroll(-9999);
    CHECK(view(line) == "3[2002]/1[$ ]4[ ]/");
}

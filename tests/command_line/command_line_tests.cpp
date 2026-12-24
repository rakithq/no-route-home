#include "command_line/command_line.hpp"
#include "rakit_test.hpp"

#include <cstddef>
#include <string>

using no_route_home::command_line::CommandLine;
using no_route_home::command_line::Line;
using no_route_home::command_line::Part;

namespace {

constexpr int prompt = 1;
constexpr int typed = 2;
constexpr int normal = 3;

CommandLine with_prompt() {
    CommandLine line(typed);
    line.set_prompt({{.text = "$ ", .style = prompt}});
    return line;
}

// The rows of the view, each with a / at its end. A part is its style and its
// text, for example 1[$ ].
std::string view(const CommandLine& line, std::size_t columns, std::size_t rows) {
    std::string all;
    for (const Line& row : line.view({.columns = columns, .rows = rows})) {
        for (const Part& part : row) {
            all += std::to_string(part.style) + "[" + part.text + "]";
        }
        all += '/';
    }
    return all;
}

} // namespace

TEST_CASE("typed text comes after the prompt") {
    CommandLine line = with_prompt();
    CHECK(view(line, 20, 5) == "1[$ ]/");
    line.type("l");
    line.type("s");
    CHECK(view(line, 20, 5) == "1[$ ]2[ls]/");
}

TEST_CASE("erase deletes one character, also one with more than one byte") {
    CommandLine line = with_prompt();
    line.type("a\u00e9\u20ac");
    line.erase();
    CHECK(view(line, 20, 5) == "1[$ ]2[a\u00e9]/");
    line.erase();
    line.erase();
    line.erase();
    CHECK(view(line, 20, 5) == "1[$ ]/");
}

TEST_CASE("enter gives the typed text and starts an empty line") {
    CommandLine line = with_prompt();
    line.type("ls");
    CHECK(line.enter() == "ls");
    CHECK(view(line, 20, 5) == "1[$ ]/");
    CHECK(line.enter().empty());
}

TEST_CASE("the output is above the prompt, with the oldest line at the top") {
    CommandLine line = with_prompt();
    line.print({{.text = "one", .style = normal}});
    line.print({});
    line.print({{.text = "a", .style = normal}, {.text = "b", .style = prompt}});
    CHECK(view(line, 20, 5) == "3[one]//3[a]1[b]/1[$ ]/");
}

TEST_CASE("a full screen shows the newest rows") {
    CommandLine line = with_prompt();
    for (const char* const text : {"one", "two", "three"}) {
        line.print({{.text = text, .style = normal}});
    }
    CHECK(view(line, 20, 3) == "3[two]/3[three]/1[$ ]/");
    CHECK(view(line, 20, 1) == "1[$ ]/");
}

TEST_CASE("a long line continues in the next row and keeps its styles") {
    CommandLine line = with_prompt();
    line.print({{.text = "abc", .style = normal}, {.text = "defghij", .style = prompt}});
    CHECK(view(line, 4, 9) == "3[abc]1[d]/1[efgh]/1[ij]/1[$ ]/");
    // The top of the screen can be in the middle of a line.
    CHECK(view(line, 4, 2) == "1[ij]/1[$ ]/");
}

TEST_CASE("an output line that fills its row adds no empty row") {
    CommandLine line = with_prompt();
    line.print({{.text = "abcd", .style = normal}});
    CHECK(view(line, 4, 9) == "3[abcd]/1[$ ]/");
}

TEST_CASE("a character with more than one byte takes one cell") {
    CommandLine line = with_prompt();
    line.print({{.text = "\u00e9\u00e9\u00e9\u00e9\u00e9", .style = normal}});
    CHECK(view(line, 4, 9) == "3[\u00e9\u00e9\u00e9\u00e9]/3[\u00e9]/1[$ ]/");
}

TEST_CASE("the caret has a free cell when the typed text fills its row") {
    CommandLine line = with_prompt();
    line.type("a");
    CHECK(view(line, 4, 9) == "1[$ ]2[a]/");
    line.type("b");
    CHECK(view(line, 4, 9) == "1[$ ]2[ab]//");
    line.type("c");
    CHECK(view(line, 4, 9) == "1[$ ]2[ab]/2[c]/");
}

TEST_CASE("the progress is between the output and the prompt, and an empty one takes no row") {
    CommandLine line = with_prompt();
    line.print({{.text = "old", .style = normal}});
    line.set_progress({{.text = "10 %", .style = normal}});
    line.set_prompt({});
    line.type("ls");
    CHECK(view(line, 20, 5) == "3[old]/3[10 %]/2[ls]/");
    // It changes in its place.
    line.set_progress({{.text = "20 %", .style = normal}});
    CHECK(view(line, 20, 5) == "3[old]/3[20 %]/2[ls]/");
    CHECK(view(line, 20, 2) == "3[20 %]/2[ls]/");
    line.set_progress({});
    CHECK(view(line, 20, 5) == "3[old]/2[ls]/");
}

TEST_CASE("scroll counts the rows of the progress") {
    CommandLine line = with_prompt();
    line.print({{.text = "old", .style = normal}});
    line.set_progress({{.text = "10 %..", .style = normal}});
    line.scroll(9, {.columns = 4, .rows = 2});
    CHECK(view(line, 4, 2) == "3[old]/3[10 %]/");
}

TEST_CASE("clear removes the output, and the prompt and the typed text stay") {
    CommandLine line = with_prompt();
    line.print({{.text = "one", .style = normal}});
    line.type("l");
    line.clear();
    CHECK(view(line, 20, 5) == "1[$ ]2[l]/");
    line.print({{.text = "two", .style = normal}});
    CHECK(view(line, 20, 5) == "3[two]/1[$ ]2[l]/");
}

TEST_CASE("scroll shows older rows, and stops at the oldest and at the newest one") {
    CommandLine line = with_prompt();
    for (const char* text : {"a", "b", "c", "d"}) {
        line.print({{.text = text, .style = normal}});
    }
    CHECK(view(line, 20, 3) == "3[c]/3[d]/1[$ ]/");
    CHECK(!line.is_scrolled());
    line.scroll(1, {.columns = 20, .rows = 3});
    CHECK(view(line, 20, 3) == "3[b]/3[c]/3[d]/");
    CHECK(line.is_scrolled());
    line.scroll(9, {.columns = 20, .rows = 3});
    CHECK(view(line, 20, 3) == "3[a]/3[b]/3[c]/");
    line.scroll(-1, {.columns = 20, .rows = 3});
    CHECK(view(line, 20, 3) == "3[b]/3[c]/3[d]/");
    line.scroll(-9, {.columns = 20, .rows = 3});
    CHECK(view(line, 20, 3) == "3[c]/3[d]/1[$ ]/");
    CHECK(!line.is_scrolled());
}

TEST_CASE("scroll goes through the rows of a long line") {
    CommandLine line = with_prompt();
    line.print({{.text = "abcdefgh", .style = normal}});
    line.type("xyz");
    CHECK(view(line, 4, 2) == "1[$ ]2[xy]/2[z]/");
    line.scroll(1, {.columns = 4, .rows = 2});
    CHECK(view(line, 4, 2) == "3[efgh]/1[$ ]2[xy]/");
    line.scroll(9, {.columns = 4, .rows = 2});
    CHECK(view(line, 4, 2) == "3[abcd]/3[efgh]/");
}

TEST_CASE("scroll counts an empty line as one row") {
    CommandLine line = with_prompt();
    line.print({{.text = "a", .style = normal}});
    line.print({});
    line.print({{.text = "", .style = normal}});
    line.scroll(9, {.columns = 20, .rows = 2});
    CHECK(view(line, 20, 2) == "3[a]//");
}

TEST_CASE("with few rows, there is nothing to scroll") {
    CommandLine line = with_prompt();
    line.print({{.text = "a", .style = normal}});
    line.scroll(1, {.columns = 20, .rows = 3});
    CHECK(view(line, 20, 3) == "3[a]/1[$ ]/");
    CHECK(!line.is_scrolled());
}

TEST_CASE("the view goes back to the newest row when the player types, and after clear") {
    CommandLine line = with_prompt();
    for (const char* text : {"a", "b", "c", "d"}) {
        line.print({{.text = text, .style = normal}});
    }
    const auto scroll = [&line] {
        line.scroll(1, {.columns = 20, .rows = 2});
        CHECK(line.is_scrolled());
    };
    scroll();
    line.type("x");
    CHECK(view(line, 20, 2) == "3[d]/1[$ ]2[x]/");
    scroll();
    line.erase();
    CHECK(view(line, 20, 2) == "3[d]/1[$ ]/");
    scroll();
    CHECK(line.enter().empty());
    CHECK(view(line, 20, 2) == "3[d]/1[$ ]/");
    scroll();
    line.clear();
    CHECK(view(line, 20, 2) == "1[$ ]/");
}

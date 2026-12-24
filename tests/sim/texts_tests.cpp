#include "rakit_test.hpp"
#include "sim/texts.hpp"
#include "test_texts.hpp"

#include <string>
#include <vector>

using no_route_home::sim::Key;
using no_route_home::sim::Texts;
using no_route_home::test::report_to;

TEST_CASE("a text file has a key and a text in each line") {
    std::vector<std::string> problems;
    const Texts texts("# The shell\n"
                      "shell.one = One\n"
                      "\n"
                      "  shell.two=Two words  \n"
                      "sum = 1 + 1 = 2",
                      report_to(problems));
    CHECK(texts.get(Key{"shell.one"}) == "One");
    CHECK(texts.get(Key{"shell.two"}) == "Two words");
    CHECK(texts.get(Key{"sum"}) == "1 + 1 = 2");
    CHECK(problems.empty());
}

// An editor on Windows can change the ends of the lines.
TEST_CASE("a text file can have the line ends of Windows") {
    std::vector<std::string> problems;
    const Texts texts("a = one\r\n\r\nb = two\r\n", report_to(problems));
    CHECK(texts.get(Key{"a"}) == "one");
    CHECK(texts.get(Key{"b"}) == "two");
    CHECK(problems.empty());
}

TEST_CASE("values go to the places with their names") {
    std::vector<std::string> problems;
    const Texts texts("copy = {file} goes from {from} to {to}. {file} is safe.\n",
                      report_to(problems));
    const std::string text = texts.get(Key{"copy"}, {
                                                        {.place = "to", .text = "B"},
                                                        {.place = "file", .text = "x.txt"},
                                                        {.place = "from", .text = "A"},
                                                    });
    CHECK(text == "x.txt goes from A to B. x.txt is safe.");
}

// The player types some of the values, so a value can look like a place.
TEST_CASE("a value with braces does not change") {
    std::vector<std::string> problems;
    const Texts texts("two = {a} and {b}\n", report_to(problems));
    const std::string text =
        texts.get(Key{"two"}, {{.place = "a", .text = "{b}"}, {.place = "b", .text = "{a}"}});
    CHECK(text == "{b} and {a}");
}

TEST_CASE("a place with no value, and a brace with no end, stay as they are") {
    std::vector<std::string> problems;
    const Texts texts("a = {what} and {x\n", report_to(problems));
    const std::string text = texts.get(Key{"a"}, {{.place = "x", .text = "1"}});
    CHECK(text == "{what} and {x");
}

TEST_CASE("a key with no text shows the key and writes a warning") {
    std::vector<std::string> problems;
    const Texts texts("shell.one = One\n", report_to(problems));
    CHECK(problems.empty());
    CHECK(texts.get(Key{"shell"}) == "shell");
    REQUIRE(problems.size() == 1);
    CHECK(problems.front().contains("shell"));
}

TEST_CASE("a wrong line and a key that comes twice are reported with their line") {
    std::vector<std::string> problems;
    const Texts texts("a = one\nno text here\n = no key\na = two\n", report_to(problems));
    REQUIRE(problems.size() == 3);
    CHECK(problems[0].contains("line 2"));
    CHECK(problems[1].contains("line 3"));
    CHECK(problems[2].contains("line 4"));
    CHECK(texts.get(Key{"a"}) == "one");
}

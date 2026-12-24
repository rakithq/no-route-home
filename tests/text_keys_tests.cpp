// Compares the text file with the code.
#include "rakit_test.hpp"
#include "test_texts.hpp"

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <string_view>

namespace {

using Names = std::set<std::string>;

// The names of all Key{"..."} in the C++ files of the game.
Names keys_in_code() {
    constexpr std::string_view start = "Key{\"";
    Names names;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(NO_ROUTE_HOME_SOURCE)) {
        if (entry.path().extension() != ".cpp") {
            continue;
        }
        const std::string code = no_route_home::test::read_file(entry.path().string());
        for (std::size_t place = code.find(start); place != std::string::npos;
             place = code.find(start, place)) {
            place += start.size();
            names.insert(code.substr(place, code.find('"', place) - place));
        }
    }
    return names;
}

Names keys_in_file() {
    Names names;
    std::istringstream file(no_route_home::test::read_file(NO_ROUTE_HOME_ASSETS "text/en.txt"));
    for (std::string line; std::getline(file, line);) {
        if (!line.empty() && !line.starts_with('#')) {
            names.insert(line.substr(0, line.find(' ')));
        }
    }
    return names;
}

// Prints the names that are only in the first set, and gives their number.
int only_in(const Names& first, const Names& second, const char* problem) {
    int count = 0;
    for (const std::string& name : first) {
        if (!second.contains(name)) {
            std::printf("%s: %s\n", problem, name.c_str());
            ++count;
        }
    }
    return count;
}

} // namespace

TEST_CASE("each key in the code has a text, and the code uses each text") {
    const Names code = keys_in_code();
    const Names file = keys_in_file();
    REQUIRE(!code.empty());
    CHECK(only_in(code, file, "the text file has no text for") == 0);
    CHECK(only_in(file, code, "the code does not use the text") == 0);
}

// The text file of the game, for tests.
#pragma once

#include "sim/texts.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace no_route_home::test {

[[nodiscard]] inline std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// Keeps each problem in `problems`, and also prints it.
[[nodiscard]] inline sim::Texts::Report report_to(std::vector<std::string>& problems) {
    return [&problems](std::string_view problem) {
        std::printf("%.*s\n", static_cast<int>(problem.size()), problem.data());
        problems.emplace_back(problem);
    };
}

// The real words of the game.
[[nodiscard]] inline sim::Texts real_texts(std::vector<std::string>& problems) {
    return {read_file(NO_ROUTE_HOME_ASSETS "text/en.txt"), report_to(problems)};
}

} // namespace no_route_home::test

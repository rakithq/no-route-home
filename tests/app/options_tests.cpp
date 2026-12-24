#include "app/options.hpp"
#include "rakit_test.hpp"

#include <array>
#include <optional>

using no_route_home::app::Options;
using no_route_home::app::read_options;

TEST_CASE("no options start the game in a window") {
    const std::optional<Options> options = read_options({});
    REQUIRE(options.has_value());
    CHECK(!options->version);
    CHECK(options->screenshot.empty());
    CHECK(options->measure.empty());
}

TEST_CASE("--version writes the version") {
    const std::optional<Options> options = read_options(std::array{"--version"});
    REQUIRE(options.has_value());
    CHECK(options->version);
}

TEST_CASE("--screenshot takes the name of a file") {
    const std::optional<Options> options = read_options(std::array{"--screenshot", "shell.png"});
    REQUIRE(options.has_value());
    CHECK(options->screenshot == "shell.png");
    CHECK(!options->version);
}

TEST_CASE("--measure takes the name of a file") {
    const std::optional<Options> options = read_options(std::array{"--measure", "times.csv"});
    REQUIRE(options.has_value());
    CHECK(options->measure == "times.csv");
    CHECK(options->screenshot.empty());
}

TEST_CASE("wrong options are not valid") {
    CHECK(!read_options(std::array{"--help"}));
    CHECK(!read_options(std::array{"--screenshot"}));
    CHECK(!read_options(std::array{"--screenshot", ""}));
    CHECK(!read_options(std::array{"--measure"}));
    CHECK(!read_options(std::array{"--measure", ""}));
    CHECK(!read_options(std::array{"--measure", "times.csv", "more"}));
    CHECK(!read_options(std::array{"--version", "--screenshot"}));
    CHECK(!read_options(std::array{"shell.png"}));
    CHECK(!read_options(std::array{"--screenshot", "shell.png", "more"}));
}

// The options of the program.
#pragma once

#include <optional>
#include <span>
#include <string>

namespace no_route_home::app {

struct Options {
    // Write the version and end.
    bool version = false;
    // Save a picture of the screen to this PNG file, with no window.
    std::string screenshot;
    // Measure the frame times, and write them to this file.
    std::string measure;
};

// Reads the arguments after the program name. Gives nothing when they are not
// valid.
[[nodiscard]] std::optional<Options> read_options(std::span<const char* const> arguments);

} // namespace no_route_home::app

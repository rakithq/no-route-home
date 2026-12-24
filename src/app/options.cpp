#include "app/options.hpp"

#include <optional>
#include <span>
#include <string_view>

namespace no_route_home::app {

std::optional<Options> read_options(std::span<const char* const> arguments) {
    Options options;
    if (arguments.empty()) {
        return options;
    }
    const std::string_view name = arguments[0];
    if (name == "--version" && arguments.size() == 1) {
        options.version = true;
        return options;
    }
    if (arguments.size() != 2 || std::string_view(arguments[1]).empty()) {
        return std::nullopt;
    }
    if (name == "--screenshot") {
        options.screenshot = arguments[1];
        return options;
    }
    if (name == "--measure") {
        options.measure = arguments[1];
        return options;
    }
    return std::nullopt;
}

} // namespace no_route_home::app

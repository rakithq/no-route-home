// The version of the game.
#pragma once

#include <string_view>

namespace no_route_home::sim {

// The version as MAJOR.MINOR.PATCH, for example "0.1.0". The number comes from
// CMakeLists.txt.
[[nodiscard]] std::string_view version() noexcept;

} // namespace no_route_home::sim

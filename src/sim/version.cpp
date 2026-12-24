#include "sim/version.hpp"

#include <string_view>

namespace no_route_home::sim {

std::string_view version() noexcept {
    return NO_ROUTE_HOME_VERSION;
}

} // namespace no_route_home::sim

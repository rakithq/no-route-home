#include "rakit_test.hpp"
#include "sim/version.hpp"

TEST_CASE("the version is the version of the CMake project") {
    CHECK(no_route_home::sim::version() == EXPECTED_VERSION);
}

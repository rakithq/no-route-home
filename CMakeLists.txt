cmake_minimum_required(VERSION 3.28)

# The version of the game. This is the only place that has it.
project(no_route_home
    VERSION 0.1.0
    DESCRIPTION "No Route Home: a hacking game"
    LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(BuildSettings)

option(NO_ROUTE_HOME_BUILD_TESTS "Build the tests" ON)

add_subdirectory(src/sim)
add_subdirectory(src/app)
if(NO_ROUTE_HOME_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

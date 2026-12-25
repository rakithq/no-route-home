cmake_minimum_required(VERSION 3.28)

# The version of the game. This is the only place that has it.
project(no_route_home
    VERSION 0.1.0
    DESCRIPTION "No Route Home: a hacking game"
    LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

option(NO_ROUTE_HOME_BUILD_APP
    "Build the screen and the app (needs SDL3, and downloads Rakit UI). OFF builds only the parts that need no window" ON)
option(NO_ROUTE_HOME_BUILD_TESTS "Build the tests" ON)

# MSVC: the C++ runtime is a part of the program, so that a player does not have
# to install it. The libraries need the same setting, so it comes before them.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The libraries come before the compile settings of the game, so that the
# warnings of the game do not apply to them.
if(NO_ROUTE_HOME_BUILD_APP)
    include(Dependencies)
endif()
include(BuildSettings)

add_subdirectory(src/sim)
add_subdirectory(src/mission)
add_subdirectory(src/command_line)
if(NO_ROUTE_HOME_BUILD_APP)
    add_subdirectory(src/screen)
    add_subdirectory(src/app)
    include(Package)
endif()
if(NO_ROUTE_HOME_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

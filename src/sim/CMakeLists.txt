# The simulation: all rules of the game. This library links to nothing, so that
# tests can play the full game with no window and no sound.
# scripts/check-includes.sh checks its includes.
add_library(no_route_home_sim STATIC connections.cpp files.cpp goals.cpp parse.cpp simulation.cpp
    texts.cpp trace.cpp version.cpp)
target_include_directories(no_route_home_sim PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_compile_definitions(no_route_home_sim PRIVATE
    "NO_ROUTE_HOME_VERSION=\"${PROJECT_VERSION}\"")

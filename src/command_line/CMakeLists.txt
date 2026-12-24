# The line that the player edits. This library links to nothing, not even to the
# simulation.
add_library(no_route_home_command_line STATIC command_line.cpp)
target_include_directories(no_route_home_command_line PUBLIC "${PROJECT_SOURCE_DIR}/src")

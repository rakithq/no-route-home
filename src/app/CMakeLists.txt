# The program that shows the simulation to the player.
add_executable(no_route_home main.cpp)
target_link_libraries(no_route_home PRIVATE no_route_home_sim)
set_target_properties(no_route_home PROPERTIES
    OUTPUT_NAME no-route-home
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/game")

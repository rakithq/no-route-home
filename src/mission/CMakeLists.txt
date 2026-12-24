# The first mission, as a value for the simulation.
add_library(no_route_home_mission STATIC first_mission.cpp)
target_link_libraries(no_route_home_mission PUBLIC no_route_home_sim)

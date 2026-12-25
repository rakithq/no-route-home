# Connects the simulation and the command line to the UI. It has no
# window and no graphics card, so that tests can use the real UI documents.
add_library(no_route_home_screen STATIC route.cpp screen.cpp)
target_link_libraries(no_route_home_screen
    PUBLIC no_route_home_sim no_route_home_command_line rakit::ui
    PRIVATE rakit::ui_desktop)

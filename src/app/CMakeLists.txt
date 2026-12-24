# The program: the window, the graphics card, the input and the files. What needs
# no SDL3 is in its own library, so that a test can use it.
add_library(no_route_home_options STATIC measurement.cpp options.cpp)
target_link_libraries(no_route_home_options PUBLIC no_route_home_screen)

add_executable(no_route_home
    main.cpp frame.cpp game_window.cpp measure.cpp screenshot.cpp window.cpp)
target_link_libraries(no_route_home PRIVATE
    no_route_home_options no_route_home_mission no_route_home_screen
    rakit::ui_sdl3_gpu SDL3::SDL3)
# WIN32_EXECUTABLE: Windows opens no console window next to the game.
set_target_properties(no_route_home PROPERTIES
    OUTPUT_NAME no-route-home
    WIN32_EXECUTABLE ON
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/game")

# The game reads its assets from the folder next to the program. This runs in
# each build, so a changed asset needs no change of the code.
add_custom_target(no_route_home_assets ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${PROJECT_SOURCE_DIR}/assets" "${PROJECT_BINARY_DIR}/game/assets"
    COMMENT "Copying the assets"
    VERBATIM)
add_dependencies(no_route_home no_route_home_assets)

# Windows looks for SDL3.dll next to the program.
if(WIN32)
    add_custom_command(TARGET no_route_home POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:no_route_home>"
        VERBATIM)
endif()

add_library(rakit_test_runner STATIC support/rakit_test_main.cpp)
target_include_directories(rakit_test_runner PUBLIC support)
target_compile_definitions(rakit_test_runner PUBLIC
    "NO_ROUTE_HOME_ASSETS=\"${PROJECT_SOURCE_DIR}/assets/\"")

# Adds a test program that uses the test runner in support/.
#   no_route_home_add_test(<name> SOURCES <files...> LIBRARIES <targets...>)
function(no_route_home_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE rakit_test_runner ${arg_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

no_route_home_add_test(no_route_home_sim_tests
    SOURCES sim/clock_tests.cpp sim/complete_tests.cpp sim/connection_tests.cpp sim/goal_tests.cpp sim/simulation_tests.cpp sim/task_tests.cpp sim/texts_tests.cpp sim/trace_tests.cpp sim/version_tests.cpp
    LIBRARIES no_route_home_sim)
target_compile_definitions(no_route_home_sim_tests PRIVATE
    "EXPECTED_VERSION=\"${PROJECT_VERSION}\"")

no_route_home_add_test(no_route_home_mission_tests
    SOURCES mission/first_mission_tests.cpp
    LIBRARIES no_route_home_mission)

no_route_home_add_test(no_route_home_command_line_tests
    SOURCES command_line/command_line_tests.cpp
    LIBRARIES no_route_home_command_line)

no_route_home_add_test(no_route_home_text_keys_tests
    SOURCES text_keys_tests.cpp
    LIBRARIES no_route_home_sim)
target_compile_definitions(no_route_home_text_keys_tests PRIVATE
    "NO_ROUTE_HOME_SOURCE=\"${PROJECT_SOURCE_DIR}/src\"")

if(NO_ROUTE_HOME_BUILD_APP)
    no_route_home_add_test(no_route_home_screen_tests
        SOURCES screen/job_screen_tests.cpp screen/route_tests.cpp screen/screen_tests.cpp screen/trace_screen_tests.cpp
        LIBRARIES no_route_home_screen no_route_home_mission)
    target_compile_definitions(no_route_home_screen_tests PRIVATE
        "NO_ROUTE_HOME_TEST_FILES=\"${CMAKE_CURRENT_BINARY_DIR}/files\"")

    no_route_home_add_test(no_route_home_options_tests
        SOURCES app/measurement_tests.cpp app/options_tests.cpp
        LIBRARIES no_route_home_options no_route_home_mission)

    string(REPLACE "." "\\." version_pattern "${PROJECT_VERSION}")
    add_test(NAME the_program_writes_its_version COMMAND no_route_home --version)
    set_tests_properties(the_program_writes_its_version PROPERTIES
        PASS_REGULAR_EXPRESSION "^No Route Home ${version_pattern}\r?\n$")

    add_test(NAME the_program_names_a_missing_text_file
        COMMAND "${CMAKE_COMMAND}" "-DPROGRAM_FOLDER=$<TARGET_FILE_DIR:no_route_home>"
            "-DPROGRAM=$<TARGET_FILE_NAME:no_route_home>"
            "-DWORK_FOLDER=${CMAKE_CURRENT_BINARY_DIR}/files/missing-text-file"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/app/missing_text_file.cmake")

    if(WIN32)
        set(sdl_library "$<TARGET_FILE_NAME:SDL3::SDL3>")
    else()
        set(sdl_library "$<TARGET_SONAME_FILE_NAME:SDL3::SDL3>")
    endif()
    add_test(NAME the_game_folder_is_complete
        COMMAND "${CMAKE_COMMAND}" "-DBUILD_FOLDER=${PROJECT_BINARY_DIR}"
            "-DWORK_FOLDER=${CMAKE_CURRENT_BINARY_DIR}/files/game-folder"
            "-DPROGRAM=$<TARGET_FILE_NAME:no_route_home>" "-DSDL_LIBRARY=${sdl_library}"
            "-DVERSION=${PROJECT_VERSION}" "-DSANITIZERS=${RAKIT_SANITIZE}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/app/game_folder.cmake")
endif()

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME the_script_draws_the_picture_of_the_city
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/draw-city.py" --check)
endif()

# The scripts need a POSIX shell.
if(UNIX)
    add_test(NAME check_includes
        COMMAND sh scripts/check-includes.sh
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    foreach(script IN ITEMS check_includes check_install_packages)
        add_test(NAME ${script}_script
            COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/scripts/${script}.sh" "${PROJECT_SOURCE_DIR}")
    endforeach()
endif()

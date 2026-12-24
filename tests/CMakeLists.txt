add_library(rakit_test_runner STATIC support/rakit_test_main.cpp)
target_include_directories(rakit_test_runner PUBLIC support)

# Adds a test program that uses the test runner in support/.
#   no_route_home_add_test(<name> SOURCES <files...> LIBRARIES <targets...>)
function(no_route_home_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE rakit_test_runner ${arg_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

no_route_home_add_test(no_route_home_sim_tests
    SOURCES sim/version_tests.cpp
    LIBRARIES no_route_home_sim)
target_compile_definitions(no_route_home_sim_tests PRIVATE
    "EXPECTED_VERSION=\"${PROJECT_VERSION}\"")

string(REPLACE "." "\\." version_pattern "${PROJECT_VERSION}")
add_test(NAME the_program_writes_its_version COMMAND no_route_home)
set_tests_properties(the_program_writes_its_version PROPERTIES
    PASS_REGULAR_EXPRESSION "^No Route Home ${version_pattern}\r?\n$")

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

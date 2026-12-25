# The folder that a player gets: the program with all its files, the licenses
# and a short note. It works in each place, and nothing in it needs an
# installation.
#
#   cmake --build --preset release --target package
#
# makes an archive of the folder in build/release: a ZIP file on Windows, and a
# .tar.gz file on Linux, because a ZIP file can lose the right to run the
# program. tests/app/game_folder.cmake checks the folder.

# Without this, "cmake --install" puts the files into a folder of the system.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set_property(CACHE CMAKE_INSTALL_PREFIX PROPERTY VALUE "${PROJECT_BINARY_DIR}/no-route-home")
endif()

# On Linux, the program looks for SDL3 in its own folder first.
set_target_properties(no_route_home PROPERTIES INSTALL_RPATH "$ORIGIN")
install(TARGETS no_route_home RUNTIME DESTINATION .)
if(WIN32)
    install(FILES "$<TARGET_FILE:SDL3::SDL3>" DESTINATION .)
else()
    # The program knows the library by this name. The file itself has a longer one.
    install(PROGRAMS "$<TARGET_FILE:SDL3::SDL3>" DESTINATION .
        RENAME "$<TARGET_SONAME_FILE_NAME:SDL3::SDL3>")
endif()
install(DIRECTORY "${PROJECT_SOURCE_DIR}/assets" DESTINATION .)

configure_file("${PROJECT_SOURCE_DIR}/package/README.txt.in" "${PROJECT_BINARY_DIR}/README.txt"
    @ONLY NEWLINE_STYLE LF)
install(FILES "${PROJECT_BINARY_DIR}/README.txt" "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION .)
install(FILES "${PROJECT_SOURCE_DIR}/package/SDL3-LICENSE.txt" DESTINATION licenses
    RENAME SDL3.txt)
install(FILES "${rakit_ui_SOURCE_DIR}/LICENSE" DESTINATION licenses RENAME rakit-ui.txt)
install(FILES "${rakit_ui_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" DESTINATION licenses
    RENAME rakit-ui-third-party.txt)

if(WIN32)
    set(CPACK_GENERATOR ZIP)
    set(system windows)
else()
    set(CPACK_GENERATOR TGZ)
    set(system linux)
endif()
set(CPACK_PACKAGE_FILE_NAME "no-route-home-${PROJECT_VERSION}-${system}")
set(CPACK_VERBATIM_VARIABLES ON)
include(CPack)

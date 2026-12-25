# Makes the folder that a player gets, in a new place with a space in its name.
# The folder must have all files and no other file, and the program must start
# from it. This needs no window and no graphics card.
#
#   cmake -DBUILD_FOLDER=DIR -DWORK_FOLDER=DIR -DPROGRAM=NAME
#         -DSDL_LIBRARY=NAME -DVERSION=X.Y.Z -DSANITIZERS=LIST -P game_folder.cmake
set(folder "${WORK_FOLDER}/No Route Home")
file(REMOVE_RECURSE "${WORK_FOLDER}")
file(MAKE_DIRECTORY "${WORK_FOLDER}")
execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD_FOLDER}" --prefix "${folder}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "the installation ended with ${status}: ${output}")
endif()

# A new asset needs a new line here.
set(expected
    "${PROGRAM}" "${SDL_LIBRARY}" LICENSE README.txt
    assets/LICENSE.md
    assets/fonts/Barlow-Medium.ttf
    assets/fonts/Barlow-OFL.txt
    assets/fonts/BarlowCondensed-Medium.ttf
    assets/fonts/BarlowCondensed-OFL.txt
    assets/fonts/BarlowCondensed-SemiBold.ttf
    assets/fonts/IBMPlexMono-OFL.txt
    assets/fonts/IBMPlexMono-Regular.ttf
    assets/fonts/IBMPlexMono-SemiBold.ttf
    assets/text/en.txt
    assets/ui/city.png
    assets/ui/shell.css
    assets/ui/shell.html
    licenses/SDL3.txt licenses/rakit-ui.txt licenses/rakit-ui-third-party.txt)
file(GLOB_RECURSE found RELATIVE "${folder}" "${folder}/*")
set(missing ${expected})
list(REMOVE_ITEM missing ${found})
if(missing)
    message(FATAL_ERROR "the folder does not have: ${missing}")
endif()
set(unknown ${found})
list(REMOVE_ITEM unknown ${expected})
if(unknown)
    message(FATAL_ERROR "the folder also has: ${unknown}")
endif()
foreach(file IN LISTS found)
    file(SIZE "${folder}/${file}" size)
    if(size EQUAL 0)
        message(FATAL_ERROR "this file is empty: ${file}")
    endif()
endforeach()

file(READ "${folder}/README.txt" note)
string(FIND "${note}" "No Route Home ${VERSION}\n" position)
if(NOT position EQUAL 0)
    message(FATAL_ERROR "the note does not start with the name and the version of the game")
endif()

# The current folder is not the folder of the game.
execute_process(COMMAND "${folder}/${PROGRAM}" --version WORKING_DIRECTORY "${WORK_FOLDER}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT status EQUAL 0 OR NOT output MATCHES "^No Route Home ")
    message(FATAL_ERROR "the program does not start, exit status ${status}: ${output}")
endif()

# A computer of a player can have no SDL3 and no C++ runtime from Microsoft.
if(CMAKE_HOST_WIN32)
    # The code for the address sanitizer has the name of the runtime in it.
    if(NOT SANITIZERS)
        foreach(file IN ITEMS "${PROGRAM}" "${SDL_LIBRARY}")
            file(STRINGS "${folder}/${file}" runtime REGEX "(MSVCP|VCRUNTIME)[0-9_]+D?\\.dll")
            if(runtime)
                message(FATAL_ERROR "${file} needs a file that is not in the folder: ${runtime}")
            endif()
        endforeach()
    endif()
else()
    execute_process(COMMAND ldd "${folder}/${PROGRAM}"
        OUTPUT_VARIABLE libraries COMMAND_ERROR_IS_FATAL ANY)
    string(FIND "${libraries}" "=> ${folder}/${SDL_LIBRARY} " position)
    if(position EQUAL -1)
        message(FATAL_ERROR "the program does not use the SDL3 in its folder:\n${libraries}")
    endif()
endif()

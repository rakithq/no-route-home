# The compile settings of the game.
#
# They are the settings of the Rakit libraries
# (https://github.com/rakithq/rakit-template). The two RAKIT_ options have the
# same names in the libraries. So when the game builds a Rakit library, the
# sanitizers check the library too.

set(RAKIT_SANITIZE "" CACHE STRING
    "Sanitizers to turn on, as a list: address, undefined, thread")
option(RAKIT_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# The game does not use C++ modules, so skip the module dependency scan.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# No exceptions and no RTTI, as in the Rakit libraries, so that the full
# program has the same standard library mode.
if(MSVC)
    string(REGEX REPLACE "/EH[a-z]*-?" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REGEX REPLACE "/GR-?" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    add_compile_options(
        $<$<COMPILE_LANGUAGE:CXX>:/EHs-c->
        $<$<COMPILE_LANGUAGE:CXX>:/GR->
        $<$<COMPILE_LANGUAGE:CXX>:/permissive->
        $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>
        /utf-8 /Zc:preprocessor)
    add_compile_definitions($<$<COMPILE_LANGUAGE:CXX>:_HAS_EXCEPTIONS=0>)
    add_compile_options(/W4)
    if(RAKIT_WARNINGS_AS_ERRORS)
        add_compile_options(/WX)
        add_link_options(/WX)
    endif()
else()
    add_compile_options(
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
    add_compile_options(
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
        -Wcast-align -Wnull-dereference -Wdouble-promotion -Wformat=2
        -Wundef
        $<$<COMPILE_LANGUAGE:CXX>:-Wold-style-cast>
        $<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>
        $<$<COMPILE_LANGUAGE:CXX>:-Woverloaded-virtual>)
    if(RAKIT_WARNINGS_AS_ERRORS)
        add_compile_options(-Werror)
    endif()
endif()

if(RAKIT_SANITIZE)
    if(MSVC)
        foreach(sanitizer IN LISTS RAKIT_SANITIZE)
            if(NOT sanitizer STREQUAL "address")
                message(FATAL_ERROR "MSVC supports only the address sanitizer, not '${sanitizer}'")
            endif()
        endforeach()
        # /RTC checks do not work together with the address sanitizer.
        foreach(var CMAKE_C_FLAGS_DEBUG CMAKE_CXX_FLAGS_DEBUG)
            string(REGEX REPLACE "/RTC[1csu]*" "" ${var} "${${var}}")
        endforeach()
        add_compile_options(/fsanitize=address /Zi)
        add_link_options(/INCREMENTAL:NO /DEBUG)
    else()
        list(JOIN RAKIT_SANITIZE "," sanitizers)
        add_compile_options(-fsanitize=${sanitizers} -fno-omit-frame-pointer -g)
        add_link_options(-fsanitize=${sanitizers})
        if("undefined" IN_LIST RAKIT_SANITIZE)
            # vptr checks need RTTI, which the game turns off.
            add_compile_options(-fno-sanitize=vptr -fno-sanitize-recover=all)
            add_link_options(-fno-sanitize=vptr)
        endif()
    endif()
endif()

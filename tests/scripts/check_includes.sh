#!/bin/sh
# Tests scripts/check-includes.sh with a small copy of the game.
#
#   sh tests/scripts/check_includes.sh SOURCE_DIR
#
# Exit status: 0 if all cases pass, 1 if not.
set -u

if [ $# -ne 1 ]; then
    echo "usage: $0 SOURCE_DIR" >&2
    exit 2
fi
source_dir=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT INT TERM
failures=0

# A game with only allowed includes.
make_game() {
    rm -rf "$work/game"
    mkdir -p "$work/game/scripts"
    cp "$source_dir/scripts/check-includes.sh" "$work/game/scripts/"
    for part in sim mission command_line screen app; do
        mkdir -p "$work/game/src/$part"
        printf '#pragma once\n#include <cstdint>\n' >"$work/game/src/$part/part.hpp"
    done
    printf '#include "sim/part.hpp"\n// #include <sys/socket.h>\n' >"$work/game/src/sim/part.cpp"
}

# Runs the script. Checks the exit status and that the output has `want`.
expect() {
    name=$1
    want_status=$2
    want=$3
    status=0
    output=$(cd "$work/game" && sh scripts/check-includes.sh 2>&1) || status=$?
    case "$output" in
        *"$want"*) found=1 ;;
        *) found=0 ;;
    esac
    if [ "$status" -ne "$want_status" ] || [ "$found" -eq 0 ]; then
        echo "FAIL $name: exit $status, want $want_status with \"$want\"; output: $output"
        failures=$((failures + 1))
    else
        echo "pass $name"
    fi
}

# Adds the line to a file of the game: the check must accept it.
accept() {
    make_game
    printf '%s\n' "$2" >>"$work/game/src/$3"
    expect "$1" 0 "check-includes: all includes are allowed"
}

# Adds the line to a file of the game: the check must refuse it.
refuse() {
    make_game
    mkdir -p "$(dirname "$work/game/src/$3")"
    printf '%s\n' "$2" >>"$work/game/src/$3"
    expect "$1" 1 "src/$3:"
}

make_game
expect "allowed includes pass" 0 "check-includes: all includes are allowed"

# One accepted and one refused example for each part.
accept "the simulation can use the standard library" '#include <string_view>' sim/part.cpp
refuse "the simulation cannot use the mission" '#include "mission/part.hpp"' sim/part.cpp
accept "the mission can use the simulation" '#include "sim/part.hpp"' mission/part.cpp
refuse "the mission cannot use the command line" '#include "command_line/part.hpp"' mission/part.cpp
accept "the command line can use itself" '#include "command_line/part.hpp"' command_line/part.cpp
refuse "the command line cannot use the simulation" '#include "sim/part.hpp"' command_line/part.cpp
accept "the screen can use Rakit UI" '#include "rakit_ui.h"' screen/part.cpp
refuse "the screen cannot use SDL3" '#include <SDL3/SDL_events.h>' screen/part.cpp
accept "the app can use SDL3" '#include <SDL3/SDL_events.h>' app/part.cpp
refuse "the app cannot use sockets" '#include <sys/socket.h>' app/part.cpp

accept "the screen can use the parts above it" '#include "command_line/part.hpp"' screen/part.cpp
accept "the app can use the screen" '#include "screen/part.hpp"' app/part.cpp
accept "the app can use the SDL3 backend" '#include "rakit_ui_sdl3_gpu.h"' app/part.cpp
refuse "the screen cannot use the SDL3 backend" '#include "rakit_ui_sdl3_gpu.h"' screen/part.cpp
refuse "the screen cannot use the app" '#include "app/part.hpp"' screen/part.cpp
refuse "the simulation cannot use Rakit UI" '#include "rakit_ui.h"' sim/part.cpp

for part in sim mission command_line screen app; do
    refuse "sockets fail in $part" '#include <sys/socket.h>' "$part/part.cpp"
    refuse "Windows sockets fail in $part" '#include <winsock2.h>' "$part/part.cpp"
done
refuse "the network library of SDL fails" '#include <SDL3_net/SDL_net.h>' app/part.cpp
refuse "another network library fails" '#include <curl/curl.h>' app/part.cpp
refuse "a path out of the simulation fails" '#include "sim/../app/part.hpp"' sim/part.hpp
refuse "spaces do not hide an include" '  #  include <netdb.h>' app/part.cpp
refuse "a macro as the name fails" '#include HEADER' app/part.cpp
refuse "import fails" '#import <winhttp.h>' app/part.cpp
refuse "a file with another ending is checked too" '#include <netdb.h>' sim/table.inl
refuse "a new folder needs its own rule" '#include <string>' tools/main.cpp

make_game
rm -rf "$work/game/src/sim"
expect "a missing folder is an error" 2 "src/sim"

if [ "$failures" -ne 0 ]; then
    echo "$failures case(s) failed"
    exit 1
fi

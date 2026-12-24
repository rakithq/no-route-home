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
    mkdir -p "$work/game/scripts" "$work/game/src/sim" "$work/game/src/app"
    cp "$source_dir/scripts/check-includes.sh" "$work/game/scripts/"
    printf '#pragma once\n#include <cstdint>\n' >"$work/game/src/sim/clock.hpp"
    printf '#include "sim/clock.hpp"\n#include <bit>\n// #include <sys/socket.h>\n' \
        >"$work/game/src/sim/clock.cpp"
    printf '#include "app/window.hpp"\n#include "sim/clock.hpp"\n#include <string>\n' \
        >"$work/game/src/app/main.cpp"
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

# Adds the line to a file of the game: the check must refuse it.
refuse() {
    make_game
    mkdir -p "$(dirname "$work/game/src/$3")"
    printf '%s\n' "$2" >>"$work/game/src/$3"
    expect "$1" 1 "src/$3:"
}

make_game
expect "allowed includes pass" 0 "check-includes: all includes are allowed"

refuse "sockets fail in the simulation" '#include <sys/socket.h>' sim/clock.cpp
refuse "sockets fail in the app" '#include <sys/socket.h>' app/main.cpp
refuse "Windows sockets fail in the app" '#include <winsock2.h>' app/main.cpp
refuse "a network library fails" '#include <curl/curl.h>' app/main.cpp
refuse "the simulation cannot use the app" '#include "app/window.hpp"' sim/clock.cpp
refuse "a path out of the simulation fails" '#include "sim/../app/window.hpp"' sim/clock.hpp
refuse "spaces do not hide an include" '  #  include <netdb.h>' app/main.cpp
refuse "a macro as the name fails" '#include HEADER' app/main.cpp
refuse "import fails" '#import <winhttp.h>' app/main.cpp
refuse "a file with another ending is checked too" '#include <netdb.h>' sim/table.inl
refuse "a new folder needs its own rule" '#include <string>' tools/main.cpp

make_game
rm -rf "$work/game/src/sim"
expect "a missing folder is an error" 2 "src/sim"

if [ "$failures" -ne 0 ]; then
    echo "$failures case(s) failed"
    exit 1
fi

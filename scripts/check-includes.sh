#!/bin/sh
# Checks which headers each part of the game includes:
#
# - The game has no network code, so that it can never touch a real system.
#   No header for sockets or for a network library is allowed.
# - Each part uses only the parts that the ADR gives it
#   (docs/adr/0001-five-parts.md). So a test can play the full game with no
#   window, and only the app knows the system.
#
#   scripts/check-includes.sh
#
# Run it in the root folder of the repository. Each part has its folder in src/
# and its list of allowed headers below, and all other headers are refused. For
# each refused include, the script prints one line: FILE:LINE:the include. A new
# library or a new part needs a change here.
#
# Exit status: 0 when all includes are allowed, 1 when one is not, 2 when a
# folder is missing.
set -eu

# The C++ standard library: a name with no dot and no folder.
standard='<[a-z0-9_]+>'
sim='"sim/[a-z0-9_]+\.hpp"'
mission='"mission/[a-z0-9_]+\.hpp"'
command_line='"command_line/[a-z0-9_]+\.hpp"'
screen='"screen/[a-z0-9_]+\.hpp"'
app='"app/[a-z0-9_]+\.hpp"'
# The UI library, and its helper that reads files.
rakit_ui='"rakit_ui(_desktop)?\.h"'
# The part of the UI library that draws with SDL3.
rakit_ui_sdl3='"rakit_ui_sdl3_gpu\.h"'
sdl3='<SDL3/SDL_[a-z0-9_]+\.h>'

include='[[:space:]]*#[[:space:]]*(include|import)'
allowed='^$'
# Allows the headers in the part: allow PART HEADERS...
allow() {
    part=$1
    shift
    if [ ! -d "src/$part" ]; then
        echo "check-includes: no folder src/$part" >&2
        exit 2
    fi
    for header; do
        allowed="$allowed|^src/$part/[^:]*:[0-9]+:$include[[:space:]]*$header"
    done
}

allow sim "$standard" "$sim"
allow mission "$standard" "$sim" "$mission"
allow command_line "$standard" "$command_line"
allow screen "$standard" "$sim" "$mission" "$command_line" "$screen" "$rakit_ui"
allow app "$standard" "$sim" "$mission" "$command_line" "$screen" "$app" \
    "$rakit_ui" "$rakit_ui_sdl3" "$sdl3"

wrong=$(find src -type f -exec grep -nHE "^$include" {} + | grep -vE "$allowed" || true)
if [ -n "$wrong" ]; then
    echo "$wrong"
    echo "check-includes: these includes are not allowed" >&2
    exit 1
fi
echo "check-includes: all includes are allowed"

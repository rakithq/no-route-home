#!/bin/sh
# Checks which headers the code of the game includes:
#
# - The game has no network code, so that it can never touch a real system.
#   No header for sockets or for a network library is allowed.
# - The simulation (src/sim) knows nothing about the app, so that a test can
#   play the full game with no window and no sound.
#
#   scripts/check-includes.sh
#
# Run it in the root folder of the repository. Each folder in src/ has a list
# of allowed headers below, and all other headers are refused. For each refused
# include, the script prints one line: FILE:LINE:the include. A new library or a
# new folder needs a change here.
#
# Exit status: 0 when all includes are allowed, 1 when one is not, 2 when a
# folder is missing.
set -eu

for folder in src/sim src/app; do
    if [ ! -d "$folder" ]; then
        echo "check-includes: no folder $folder" >&2
        exit 2
    fi
done

# The C++ standard library: a name with no dot and no folder.
standard='<[a-z0-9_]+>'
include='[[:space:]]*#[[:space:]]*(include|import)'
allowed="^src/sim/[^:]*:[0-9]+:$include[[:space:]]*($standard|\"sim/[a-z0-9_]+\.hpp\")"
allowed="$allowed|^src/app/[^:]*:[0-9]+:$include[[:space:]]*($standard|\"(sim|app)/[a-z0-9_]+\.hpp\")"

wrong=$(find src -type f -exec grep -nHE "^$include" {} + | grep -vE "$allowed" || true)
if [ -n "$wrong" ]; then
    echo "$wrong"
    echo "check-includes: these includes are not allowed" >&2
    exit 1
fi
echo "check-includes: all includes are allowed"

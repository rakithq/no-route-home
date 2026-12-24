# 1. The game has five parts

Status: accepted (2026-12-24)

## Context

The largest risk of the game is its rules: the shell, the tasks and the trace. They
change often, and each change needs a fast check with the same result on each
platform. A test that needs a window, a graphics card or the real time is slow, and it
does not run on each computer.

The game also promises that it cannot touch a real computer. This is easy to check
only when a small part of the code can use the system.

## Decision

The code has five parts. Each one is a folder in `src/` and a library of its own, and
the app is the program. A part uses only the parts that this table gives it.

| Part | What it does | What it can use |
| --- | --- | --- |
| Simulation (`sim`) | All rules of the game | C++ standard library |
| First mission (`mission`) | Makes the value of the mission | Simulation |
| Command line (`command_line`) | The line that the player edits, and the output lines above it | C++ standard library |
| Screen (`screen`) | Connects the simulation and the command line to the UI documents | All parts above, Rakit UI |
| App (`app`) | Window, graphics card, input, files, options | All parts above, Rakit UI, SDL3 |

1. `scripts/check-includes.sh` has one list of allowed headers for each part, and CI
   refuses all other headers. No part can use a header for a network.
2. The first three parts build and test without SDL3 and Rakit UI
   (`cmake --workflow --preset headless`). A CI job without these libraries does this.
3. The simulation gets its mission, its words and its time from the outside. It never
   reads a file or a clock.

## Consequences

- A test plays the game with typed lines, as fast as the computer permits.
- The rules and the look can change at the same time, because the interface of the
  simulation is between them.
- The command line has its own small type for a line of text, because it does not know
  the simulation. The screen changes one type into the other.
- A new library or a new part needs a change in the include check, so a reviewer sees it.

## Not chosen

- **Two parts, the rules and the program:** the command line and the UI documents then
  need a window in their tests.
- **The text field of Rakit UI for the command line:** it has no up and down keys, and
  no list of old output lines.

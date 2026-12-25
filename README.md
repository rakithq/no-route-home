# No Route Home

**A hacking game for Windows and Linux. Type commands in a shell, write your own
scripts, and get out before the trace finds you.**

![A shell panel in front of the map of a city at night: the player scans a computer, connects to it and copies a file, while a trace starts and a red line on the city comes nearer](docs/images/shell.png)

> **Status: the start.** There is no mission to play yet. The program opens a window
> with a shell, where you can go through the files of your laptop, read them, search
> in them and delete them. You can also scan a practice computer, connect to it and copy
> files, also in the background, while a trace looks for you. The
> [spec of the first milestone](docs/specs/m1-first-trace.md) tells what comes next.

The game is not a tool for real attacks. All computers in it are fake, and it
has no network code at all. A test checks this
([scripts/check-includes.sh](scripts/check-includes.sh)).

## Code and content

This repository has the code. The game will be for sale, and its story, pictures,
sounds and music are not open and not in this repository. You can build and test
the code without them.

The repository has a small set of invented test content in their place: a laptop with
some files, a practice computer, and a picture of a city. The content of the sold game
is not in it.

## Build and test

You need CMake 3.28, Ninja, a C++23 compiler (Visual Studio 2022 17.14, GCC 14 or
Clang 19), SDL 3.4 and a graphics driver for Vulkan. CMake downloads
[Rakit UI](https://github.com/rakithq/rakit-ui).

**Windows:** download `SDL3-devel-3.4.x-VC.zip` from the
[SDL releases](https://github.com/libsdl-org/SDL/releases) and unpack it. Then, in an
"x64 Native Tools Command Prompt", with your folder in the first line:

```bat
set SDL3_DIR=C:\SDL3-3.4.20\cmake
cmake --workflow --preset release
build\release\game\no-route-home.exe
```

**Linux:** install SDL 3.4 from your distribution, or
[build it](https://wiki.libsdl.org/SDL3/README-linux). Then:

```sh
cmake --workflow --preset release
build/release/game/no-route-home
```

Type `help` and press Enter to see all commands. `cat notes.txt | grep door` searches in
a file. All sizes follow the size of the window, down to 1280x720. Close the window to end
the game.

| Key | What it does |
| --- | --- |
| Left, Right, Home, End | Move the caret in the line |
| Backspace, Delete | Delete the character before the caret, or the one at the caret |
| Up, Down | Show the last 200 commands |
| Tab | Completes a command, a file or a folder. When there is more than one name, a second Tab lists them |
| Page Up, Page Down, mouse wheel | Show older output and go back. The shell keeps 2,000 lines |
| Ctrl+C | Stops a slow command, but not the tasks in the background |
| F11 | Changes to the full screen and back |

![The player completes a file name with Tab, changes an old command, and reads older output during a scan](docs/images/command-line.gif)

The practice computer has the address `192.0.2.10`:

```text
scan 192.0.2.10
connect 192.0.2.10 80
get tide-table.dat
disconnect
ls loot
```

These commands need game time, which runs as fast as real time. With `&` at the end of the
line, a scan or a copy runs in the background, and you can type the next command at once:

```text
scan 192.0.2.10 &
scan 192.0.2.10 | grep weak &
first 2
tasks
wait
```

![A scan and a copy run in the background, first gives the copy more speed, and wait moves the time to the end of each task](docs/images/tasks.gif)

All tasks share the speed of the laptop. `first 2` gives task 2 three parts of it, and each
other task one part. `wait` moves the time forward until a task finishes, and `wait 30` by
30 seconds at most. `disconnect` stops each copy that runs.
[An ADR](docs/adr/0002-fixed-steps-and-whole-numbers.md) tells how the game counts the
time.

A computer can start a trace, which looks for you while you are connected:

```text
connect 192.0.2.10 21 -u guest
scan 192.0.2.10 &
wait
disconnect
```

![A noisy way in starts a trace: the line on the city becomes red from the target, a scan makes the clock faster, and disconnect stops it](docs/images/trace.gif)

The trace of the practice computer starts after 45 seconds, or at the first noise, and
needs 60 seconds. A weak port, a `scan` and a wrong login make noise. More noise makes
it faster. The line on the city becomes red from the target to you. When all of it
is red, the trace found you, and the computer closes the connection. After `disconnect`,
the trace stands still until you connect again. In the last 15 seconds, `wait` does nothing.

| Option | What it does |
| --- | --- |
| `--version` | Writes the version and ends. On Windows, a command prompt shows it only through a pipe: `no-route-home --version \| more` |
| `--screenshot shell.png` | Saves a picture of the first screen, with no window. On Linux, it also needs a display, for example from `xvfb-run` |
| `--measure times.csv` | Types, shows new output, scrolls and runs a trace for about 40 seconds, and writes the time of each frame. [docs/benchmarks.md](docs/benchmarks.md) has the speed targets and the results |

`cmake --workflow --preset headless` builds and tests only the parts that need no window.
It needs no SDL3 and downloads nothing. `cmake --list-presets` shows the other presets,
for example `debug` and `sanitize` (`sanitize-msvc` on Windows).

To check the format and run clang-tidy with the same versions as CI, on Linux:

```sh
python3 -m venv .venv
.venv/bin/pip install -r scripts/tools-requirements.txt
export PATH="$PWD/.venv/bin:$PATH"
scripts/check-format.sh
CC=clang CXX=clang++ cmake --preset ci-sanitize -B build/clang
cmake --build build/clang
scripts/run-clang-tidy.sh build/clang
```

## The code

The code has five parts, and [an ADR](docs/adr/0001-five-parts.md) gives the reason.
[GLOSSARY.md](GLOSSARY.md) explains the words of the game.

| Folder | What it has |
| --- | --- |
| [src/sim](src/sim) | The simulation: all rules of the game. It uses only the C++ standard library. |
| [src/mission](src/mission) | The first mission |
| [src/command_line](src/command_line) | The line that the player edits, and the output lines above it |
| [src/screen](src/screen) | Connects the simulation and the command line to the UI |
| [src/app](src/app) | The program: window, graphics card, input, files and options |
| [assets](assets) | The UI documents, the fonts, the picture of the city, and all words for the player in [text/en.txt](assets/text/en.txt) |
| [tests](tests) | The tests. Only [type_in_window.sh](tests/app/type_in_window.sh) needs a display: CI types in the real window with it. |

The city is an invented place. [scripts/draw-city.py](scripts/draw-city.py) draws its
picture, and a test checks that the picture in the repository is the one from the script.
The script needs only Python 3.

The code follows the
[coding conventions](https://github.com/rakithq/rakit-template/blob/develop/docs/coding-conventions.md)
of the Rakit libraries, but it is a program, so it uses the full standard library.

## License

The code has the [zlib license](LICENSE). The fonts have the SIL Open Font License, and
[assets/LICENSE.md](assets/LICENSE.md) lists them.

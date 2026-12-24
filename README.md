# No Route Home

**A hacking game for Windows and Linux. Type commands in a shell, write your own
scripts, and get out before the trace finds you.**

![A window with a dark shell panel: the player searches a file with cat, a pipe and grep](docs/images/shell.png)

> **Status: the start.** There is no mission to play yet. The program opens a window
> with a shell, where you can go through the files of your laptop, read them, search
> in them and delete them. The
> [spec of the first milestone](docs/specs/m1-first-trace.md) tells what comes next.

The game is not a tool for real attacks. All computers in it are fake, and it
has no network code at all. A test checks this
([scripts/check-includes.sh](scripts/check-includes.sh)).

## Code and content

This repository has the code. The game will be for sale, and its story, pictures,
sounds and music are not open and not in this repository. You can build and test
the code without them.

The repository has a small set of invented test content in their place: a laptop with
some files. The content of the sold game is not in it.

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
a file. Backspace deletes. Close the window to end the game.

| Option | What it does |
| --- | --- |
| `--version` | Writes the version and ends. On Windows, a command prompt shows it only through a pipe: `no-route-home --version \| more` |
| `--screenshot shell.png` | Saves a picture of the first screen, with no window. On Linux, it also needs a display, for example from `xvfb-run` |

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
| [assets](assets) | The UI documents, the fonts, and all words for the player in [text/en.txt](assets/text/en.txt) |
| [tests](tests) | The tests. Only [type_in_window.sh](tests/app/type_in_window.sh) needs a display: CI types in the real window with it. |

The code follows the
[coding conventions](https://github.com/rakithq/rakit-template/blob/develop/docs/coding-conventions.md)
of the Rakit libraries, but it is a program, so it uses the full standard library.

## License

The code has the [zlib license](LICENSE). The fonts have the SIL Open Font License, and
[assets/LICENSE.md](assets/LICENSE.md) lists them.

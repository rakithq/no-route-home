# No Route Home

**A hacking game for Windows and Linux. Type commands in a shell, write your own
scripts, and get out before the trace finds you.**

> **Status: the start.** There is no game to play yet. The program writes only
> its version.

The game is not a tool for real attacks. All computers in it are fake, and it
has no network code at all. A test checks this
([scripts/check-includes.sh](scripts/check-includes.sh)).

## Code and content

This repository has the code. The game will be for sale, and its story, pictures,
sounds and music are not open and not in this repository. You can build and test
the code without them.

## Build and test

You need CMake 3.28, Ninja and a C++23 compiler: Visual Studio 2022 17.14, GCC 14
or Clang 19. On Windows, use an "x64 Native Tools Command Prompt".

```sh
cmake --workflow --preset debug
build/debug/game/no-route-home
```

`cmake --list-presets` shows the other presets, for example `release` and
`sanitize` (`sanitize-msvc` on Windows).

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

| Folder | What it has |
| --- | --- |
| [src/sim](src/sim) | The simulation: all rules of the game. It uses only the C++ standard library. |
| [src/app](src/app) | The program that shows the simulation |
| [tests](tests) | The tests, which need no window |

The code follows the
[coding conventions](https://github.com/rakithq/rakit-template/blob/develop/docs/coding-conventions.md)
of the Rakit libraries, but it is a program, so it uses the full standard library.

## License

The code has the [zlib license](LICENSE).

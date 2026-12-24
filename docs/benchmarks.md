# Benchmarks

The speed targets of the game are for a real Linux laptop with integrated graphics, at 1920x1080:

| Target | Limit |
| --- | --- |
| Frame rate | 60 frames per second: 99 of 100 frames take less than 16.7 ms |
| Typing | A typed key is in the next frame |
| Start | Less than 3 seconds until the first picture |
| Memory | Less than 300 MB |

## Results

There are no results yet.

## How to measure

Build the release preset, close other programs, connect the power supply, and keep the
display on. Then:

```sh
cmake --workflow --preset release
build/release/game/no-route-home --measure times.csv
```

A window opens, and the program plays three actions of 600 frames each:

- **typing**: one character in each frame. After 24 characters, Enter runs the line, which
  searches in a file with a pipe.
- **output**: `cat notes.txt` in each frame, so each frame has almost a full panel of new
  lines.
- **scrolling**: three rows in each frame, to older output and back.

On a display with 60 pictures per second, this needs about 30 seconds. The file has the
version and the graphics card, a summary for each action, and then the time of each frame. In the summary,
`slow_frames` counts the frames of 16.7 ms or more, and `p99_ms` is the time that 99 of
100 frames do not go over.

## What the numbers mean

- **Time of a frame**: from the start of the frame until the graphics card has the picture
  ready. It has the work of the simulation, the UI and the graphics card, but not the wait
  for the display. The program draws each frame in a picture of 1920x1080 and copies it to
  the window after the time stops. If it draws in the window, the graphics card first
  waits until the display lets go of an old picture, and each frame then seems to take
  16.7 ms.
- **Typing**: the program gives the new character to the UI and draws it in the same frame.
  A frame below 16.7 ms is ready for the next picture of the display.
- **Start**: from the first line of the program until the first picture is in the window.
  The time of the system before that line is not in it.
- **Memory**: the most memory that the program had (`VmHWM` in `/proc/self/status`). Only
  Linux gives this number.

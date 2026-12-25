# Benchmarks

The speed targets of the game are for a real Linux laptop with integrated graphics, at 1920x1080:

| Target | Limit |
| --- | --- |
| Frame rate | 60 frames per second: 99 of 100 frames take less than 16.7 ms |
| Typing | A typed key is in the next frame |
| Start | Less than 3 seconds until the first picture |
| Memory | Less than 300 MB |

## Results

Version 0.1.0, commit `5021b24`, on 2026-12-24. All targets are met in all three runs.

| Target | Limit | Run 1 | Run 2 | Run 3 |
| --- | --- | --- | --- | --- |
| Time of 99 of 100 frames | Less than 16.7 ms | 3.3 ms | 3.5 ms | 5.3 ms |
| Frames of 16.7 ms or more | 18 of 1,800 | 0 | 0 | 0 |
| Start | Less than 3,000 ms | 143 ms | 86 ms | 91 ms |
| Memory | Less than 300 MB | 90.7 MB | 90.7 MB | 90.7 MB |

A typed key is in the next frame: the screen tests check it, and no frame is too slow for
the next picture of the display.

The times of each action, in milliseconds:

| Run | Action | Median | 99 of 100 | Slowest |
| --- | --- | --- | --- | --- |
| 1 | typing | 2.103 | 3.032 | 4.088 |
| 1 | output | 1.845 | 2.716 | 3.996 |
| 1 | scrolling | 2.403 | 3.426 | 3.655 |
| 1 | all | 2.103 | 3.307 | 4.088 |
| 2 | typing | 2.196 | 3.193 | 3.503 |
| 2 | output | 1.870 | 2.657 | 2.973 |
| 2 | scrolling | 2.363 | 3.811 | 4.829 |
| 2 | all | 2.127 | 3.472 | 4.829 |
| 3 | typing | 2.710 | 6.258 | 8.487 |
| 3 | output | 1.960 | 2.713 | 4.316 |
| 3 | scrolling | 3.756 | 4.439 | 4.686 |
| 3 | all | 2.675 | 5.333 | 8.487 |

Run 3 was slower, and the cause is not known.

### With a trace

The action "trace" is newer than the results above. Commit `50a97ac`, on 2026-12-25, on the
same laptop: all targets are met in all three runs. No frame needed 16.7 ms or more. The
start needed 135 ms, and the program used 91.0 MB.

Each number is the slowest one of the three runs, in milliseconds, so the numbers of one row
can come from different runs:

| Action | Median | 99 of 100 | Slowest |
| --- | --- | --- | --- |
| typing | 2.271 | 3.359 | 4.924 |
| output | 2.032 | 2.735 | 3.394 |
| scrolling | 2.181 | 3.308 | 3.849 |
| trace | 2.493 | 3.650 | 5.286 |
| all | 2.236 | 3.464 | 5.286 |

### From the folder of a player

Commit `a7044eb`, on 2026-12-25, on the same laptop. The game ran from its unpacked archive
and not from the build folder. All targets are met in all three runs. No frame needed
16.7 ms or more. The slowest start needed 92.7 ms, and the program used 91.9 MB.

Each number is the slowest one of the three runs, in milliseconds:

| Action | Median | 99 of 100 | Slowest |
| --- | --- | --- | --- |
| typing | 2.399 | 3.706 | 4.787 |
| output | 2.212 | 3.146 | 3.801 |
| scrolling | 2.585 | 3.730 | 4.423 |
| trace | 2.886 | 4.060 | 6.389 |
| all | 2.498 | 3.865 | 6.389 |

### The laptop

- **Hardware:** Intel Core Ultra 5 225U (12 cores, 14 threads), 15 GB of usable memory,
  integrated Intel Graphics (Arrow Lake-U), built-in display with 1920x1200 at 60 Hz.
- **System:** Manjaro Linux 27.0 with kernel 7.1.9-1, KDE Plasma 6.8.2 on Wayland with
  scale 1, Mesa 26.2.7 (Vulkan), SDL 3.4.20.
- **Conditions:** power supply connected, power profile "performance", and the display
  could not sleep. A browser and the usual desktop programs stayed open. No build ran.
- **Start:** the files of the program were already in memory. A first start after a restart
  of the system was not measured.

## How to measure

Build the release preset, close other programs, connect the power supply, and keep the
display on. Then:

```sh
cmake --workflow --preset release
build/release/game/no-route-home --measure times.csv
```

A window opens, and the program plays four actions of 600 frames each:

- **typing**: one character in each frame. After 24 characters, Enter runs the line, which
  searches in a file with a pipe.
- **output**: `cat notes.txt` in each frame, so each frame has almost a full panel of new
  lines.
- **scrolling**: three rows in each frame, to older output and back.
- **trace**: the same as typing, but on the file server during a trace, so the clock,
  the bar and the red line on the city also change.

On a display with 60 pictures per second, this needs about 40 seconds. The file has the
version and the graphics card, a summary for each action, and then the time of each frame.
In the summary, `slow_frames` counts the frames of 16.7 ms or more, and `p99_ms` is the time
that 99 of 100 frames do not go over.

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

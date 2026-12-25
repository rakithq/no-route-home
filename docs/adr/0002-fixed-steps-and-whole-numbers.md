# 2. The game counts time in fixed steps and whole numbers

Status: accepted (2026-12-24)

## Context

The game runs in real time: a slow command takes some seconds, and later a trace looks
for the player. The app draws one picture after the other, and the time between two of
them is different on each computer. It also changes from one picture to the next.

The same commands at the same times must give the same result on each computer, so that
a test can play the full game and a developer can repeat a bug. Two things can break
this:

- **The length of a frame.** When a rule uses the time of a frame directly, two short
  frames can give a different result from one long frame. For example, a copy and a
  trace that end at almost the same time can change their order.
- **Numbers with a decimal point.** A sum of many small parts has a small error, and the
  error depends on the order of the parts, the compiler and the processor.

Some frames are also very long. A computer can go into sleep mode. On Windows, the
program gets no time while the player moves the window or its edge. The player must not
lose a mission because of this.

## Decision

1. The simulation moves only in full steps of 10 milliseconds. It keeps a time that is
   too short for a step, and uses it with the next one.
2. In the simulation, all times and all work are whole numbers. The laptop does 100
   units of work in each second, so one step is one unit.
3. The simulation reads no clock. The app gives it the time of each frame, and a test
   gives it the time that it needs.
4. One frame moves the game forward by 250 milliseconds at most. This limit is in the
   screen part and not in the simulation, because it is a rule about frames.

## Other options

- **The time of the frame in each rule.** This is less code, but the result depends on
  the frame rate, and a test cannot repeat a game.
- **Steps with the length of one picture (16.7 ms).** This length is not a whole number
  of milliseconds, and displays have different rates.
- **Steps of 1 millisecond.** This is ten times the work when a test or the player moves
  the time forward by an hour. A player does not see the difference between 1 and 10
  milliseconds.
- **No limit for a long frame.** The player then loses time that they did not see.

## Consequences

- Steps of 1, 16 and 250 milliseconds give the same output and the same result. A test
  checks this.
- A command starts and ends on a full step, so its real time can be up to 10
  milliseconds shorter or longer.
- When frames are longer than 250 milliseconds, the game runs slower than the real time.
  This is also true while the player moves the window on Windows.
- When two tasks share the speed of the laptop, one unit for each step is too large. A
  task thus counts its work in small parts of a unit, which are also whole numbers. A unit
  has 720,720 parts, because all numbers from 1 to 16 divide it: equal tasks then finish in
  the same step. A task has one share of the speed, and three after `first`. With more than
  16 shares, the rest of the division goes to the task with the lowest number.
- Each noisy command makes a trace faster by half of its first speed. A trace thus counts
  its way in half milliseconds: it does two for each millisecond at first, and one more
  after each noise. The time left is the rest of the way divided by the speed, rounded up.

# Spec: First trace (milestone 1)

Status: accepted

## Problem Statement

A player wants to feel like a hacker: type real commands, find a way into a computer, take what they need, and get out before somebody finds them. No Route Home cannot give this yet. The program only writes its version, and there is no window, no shell and no computer to connect to.

The developers have a second problem. The largest risk of the game is its shell and its trace: if these two are not good, more cities, people and missions do not help. They must be playable early, before other parts depend on them.

## Solution

Milestone 1 is one small mission that a person can play from start to end.

The player starts the program and sees a shell on a laptop, in front of a city at night. A job asks for one file from the file server of a small paper company. The player scans the computers of the company, finds a way in, copies the file, deletes the log that shows them, and disconnects. During the work, a trace can start. A clock shows how much time is left, and a line on the city becomes red from the target to the player. If the trace reaches the player, the connection closes, a screen tells why, and the player can start again.

There are two ways in. One is fast and noisy: the trace starts at once. The other is quiet: the player first finds a password on a different computer.

All rules are in the simulation, which needs no window. A test can play the full mission as fast as the computer permits, with the same result each time.

## User Stories

### Player: the start

1. As a player, I want the program to open a window with a shell that I can use immediately, so that I can start with no menu.
2. As a player, I want to see the job and its goals all the time, so that I always know what to do next.
3. As a player, I want a goal to get a mark when it is done, so that I can see my progress.
4. As a new player, I want the first line on the screen to name the `help` command, so that I know how to start.
5. As a new player, I want `help` to list all commands with one line for each, so that I can learn the game in the game.
6. As a new player, I want `help scan` to show how to use one command, with an example, so that I do not have to guess.
7. As a new player, I want `help` to mark the noisy commands, so that the danger is a choice and not a surprise.
8. As a player, I want only things on the screen that work, so that I do not try parts that are not ready.

### Player: the command line

9. As a player, I want to see each typed key immediately, so that the shell feels like a real one.
10. As a player, I want to move the caret, insert and delete in the middle of the line, so that I can correct a mistake.
11. As a player, I want the up and down keys to show my old commands, so that I do not type a long command again.
12. As a player, I want the Tab key to complete the names of commands, files and folders, so that I am fast during a trace.
13. As a player, I want Tab to show the possible names when there is more than one, so that I can select.
14. As a player, I want to type with my own keyboard layout, so that `|`, `&` and `/` are where I expect them.
15. As a player, I want Page Up, Page Down and the mouse wheel to show older lines, so that I can read a result again.
16. As a player, I want the view to go back to the newest line when I type, so that I always see my command.
17. As a player, I want a clear message when a command is wrong, with the word that is wrong, so that I can correct it.

### Player: files and computers

18. As a player, I want `ls`, `cd` and `cat` to work as in a Linux shell, so that I can use what I know.
19. As a player, I want to connect commands with `|` and filter lines with `grep`, so that I can find one name in a long file.
20. As a player, I want the prompt to show the user, the computer and the folder, so that I always know where I am.
21. As a player, I want `scan` to show the ports of a computer, the service on each port, and how I can enter, so that I can plan a way in.
22. As a player, I want `connect` to open a connection to a port with a user and a password, so that I can work on that computer.
23. As a player, I want `get` to copy a file to my laptop, so that I can deliver it.
24. As a player, I want `rm` to delete a file when I have the right to do it, so that I can remove a log.
25. As a player, I want each login to write a log on the computer that I enter, so that I must think about what I leave there.
26. As a player, I want to read the logs of a computer, so that I can find the one that shows me.
27. As a player, I want `disconnect` to need no time, so that I can escape at the last moment.

### Player: time and tasks

28. As a player, I want the game time to run while I type and think, so that the trace is a real danger.
29. As a player, I want a slow command to show its progress, so that I know how long it takes.
30. As a player, I want `&` at the end of a command to run it in the background, so that I can do something else at the same time.
31. As a player, I want `tasks` to list what runs now, with the progress and the time left, so that I can plan.
32. As a player, I want two tasks at the same time to share the speed of my laptop, so that I must choose what is important.
33. As a player, I want `first 2` to give task 2 the most speed, so that the important copy finishes before the trace.
34. As a player, I want to stop a slow command with Ctrl+C, so that a wrong command does not cost me the mission.
35. As a player, I want `wait` to move the time forward, so that I do not sit in front of a slow task.
36. As a player, I want `wait` to stop when something important happens and before the trace finds me, so that I do not lose because I waited.

### Player: the trace

37. As a player, I want a trace to start a short time after I connect, so that I cannot stay on a computer for as long as I want.
38. As a player, I want a noisy command to start the trace immediately, so that a careful player has an advantage.
39. As a player, I want a noisy command during a trace to make it faster, so that noise always has a cost.
40. As a player, I want a clear warning in the shell when a trace starts, so that I do not miss it.
41. As a player, I want to see the time that is left as a clock and as a bar, so that I can decide to stay or to leave.
42. As a player, I want to see the trace come nearer on the city, so that I feel the danger without reading a number.
43. As a player, I want a disconnect to stop the trace, so that leaving is always a safe choice.
44. As a player, I want the trace to continue from the same point when I connect to the same computer again, so that I must plan my second visit.

### Player: the end

45. As a player, I want a screen that tells me why the trace found me, so that I can do better the next time.
46. As a player, I want to start the mission again with one key, so that a failure costs little.
47. As a player, I want a screen that shows that the job is complete and how much time I used, so that I can try to be faster.
48. As a player, I want the quiet way to give me much more time, so that the work before it is worth it.
49. As a player, I want at least two different ways to complete the mission, so that I can solve it in my own way.

### Player: the window

50. As a player, I want to change the size of the window, and to use the full screen with F11, so that the game fits my screen.
51. As a player, I want the text to grow with the window, so that I can read it on a large screen.
52. As a player on Windows or Linux, I want the same game with the same rules, so that my platform does not matter.
53. As a player, I want a clear message when the game cannot start, so that I know what is wrong.
54. As a careful person, I want to know that the game cannot touch a real computer, so that I can play it without fear.

### Developer

55. As a developer, I want to play the mission in a test with typed commands and no window, so that I know that each rule works.
56. As a developer, I want the same commands at the same times to give the same result on each platform, so that I can repeat a bug.
57. As a developer, I want to build and test the simulation without SDL3 and the UI library, so that a rule change is fast to check.
58. As a developer, I want the numbers of the trace and the tasks in one place, so that I can tune the mission after somebody played it.
59. As a developer, I want all text for the player in one English text file, so that a translation is possible later.
60. As a developer, I want the program to save a picture of the screen without a window, so that I can see what a change does to the look.
61. As a developer, I want the program to measure its own frame times, so that I can check the speed targets on each computer in the same way.

## Implementation Decisions

### Parts

The game has five parts. A part uses only the parts above it in this table.

| Part | What it does | What it can use |
| --- | --- | --- |
| Simulation | All rules: computers, files, users, logs, clock, tasks, connections, trace, goals, and the shell with its commands | C++ standard library only |
| First mission | Makes the mission value of this milestone in code | Simulation |
| Command line | The text line that the player edits: text, caret, old commands. Also the list of old output lines, the wrapping of long lines and the scroll position | C++ standard library only |
| Screen | The UI documents, and the connection between the simulation, the command line and the UI | All parts above, Rakit UI |
| App | Window, graphics card, input, files on the disk, options of the program | All parts above, Rakit UI with its SDL3 backend, SDL3 |

- The check of the includes gets one list of allowed headers for each part. SDL3 is allowed only in the app. The rule against network headers stays for all parts.
- The simulation, the first mission and the command line build and test without SDL3 and Rakit UI. A build option turns the other two parts off.
- SDL3 3.4 or newer comes from the system. Rakit UI is a fixed release (0.5.0), and the build checks its hash. A new version of the library is a separate change. [Insert Beat](https://github.com/rakithq/insert-beat) does it in the same way.

### Interface of the simulation

- **Start:** the mission value, the texts and the start date and time go in, and a running game comes out. The simulation never reads a clock, a file or the system.
- **Run a line:** takes one typed line, as the player typed it.
- **Stop:** stops the slow command in the foreground (Ctrl+C).
- **Advance:** moves the time forward by a number of milliseconds.
- **Complete:** takes a line and the place of the caret, and gives the possible names. It changes nothing.
- **Read:** gives the new output lines, the prompt, the clock, the open connection, the tasks, the trace, the goals and the result of the mission.

A restart is a new start with the same values. No rule in this milestone uses random numbers. When a later rule needs them, the start number for them also comes from the outside.

An output line has a maximum of six text parts, and each part has one of five styles: prompt, typed command, normal, dim or warning. The simulation does not know colors. The number of parts is fixed, because a list in Rakit UI cannot contain another list.

### Time

- The app gives the real time of each frame to the simulation, at a rate of one to one. The time also runs while the player types.
- The simulation counts in fixed steps of 10 milliseconds and uses only whole numbers. Thus the result does not depend on the frame rate, the processor or the compiler.
- One frame moves the time forward by a maximum of 250 milliseconds. If the computer was in sleep mode, the player does not lose the mission because of it.
- In one step, tasks finish before the trace moves. If a task and the trace end in the same step, the task counts, and then the trace finds the player.

### Tasks

- `scan`, `connect` and `get` are slow commands. Each one is a task with an amount of work. All other commands finish immediately.
- The laptop has a speed of 100 units of work for each second. All tasks share it equally. After `first N`, task N has three parts of the speed, and each other task has one part. A task that finishes gives its part back. The simulation counts the work in small whole parts of a unit, and the rest of a division goes to the task with the lowest number.
- A slow command without `&` runs in the foreground. The shell shows its progress and gives no new prompt until it finishes. The player can already type the next command, but the Enter key has no effect until the prompt is back. Ctrl+C stops the slow command and brings the prompt back immediately.
- With `&`, the command gets a task number, and the prompt comes back immediately. The output of the command comes when it finishes, with its number. Numbers start at 1 and are not used again in one mission.
- `connect` cannot run in the background, because it changes the place where the shell works. On a command that finishes immediately, `&` has no effect.
- The work of `get` is one unit for each kilobyte of the file, with a minimum of 100 units.
- `wait 30` moves the time forward by 30 seconds, with a maximum of 3600. `wait` without a number moves it to the end of the next task. Both stop early when a task finishes, when a trace starts, and when a trace has only 15 seconds left on its clock. Below 15 seconds, `wait` gives a message and does nothing. `wait` without a number and without a task also gives a message.

### Shell

The shell looks like a Linux shell, but it is a small language of its own.

| Command | What it does | Noisy |
| --- | --- | --- |
| `help [command]` | Lists the commands, or explains one with an example | |
| `ls [folder]` | Lists files and folders. In a pipe, one name in each line | |
| `cd [folder]` | Changes the folder. Without a folder, goes to the home folder | |
| `cat file` | Shows a file | |
| `grep word [file]` | Shows the lines that contain the word. Large and small letters are different | |
| `rm file` | Deletes one file, not a folder | |
| `scan address` | Shows ports, services, versions and the way in | Yes |
| `connect address port [-u user] [-p password]` | Opens a connection | Only when the service is weak, or when the login is wrong |
| `disconnect` | Closes the connection | |
| `get file` | Copies a file from the connected computer to `~/loot` on the laptop | |
| `tasks` | Lists the tasks with number, progress and time left | |
| `first number` | Gives one task the most speed | |
| `wait [seconds]` | Moves the time forward | |
| `clear` | Clears the screen | |

- A line has one or more commands with `|` between them, and possibly `&` at the end. Double quotes keep spaces in a name. `grep` is the only command that reads the output of the command before it. A different command after `|` gives a message. Of the slow commands, only `scan` can be in a pipe, and `grep` then runs when the scan finishes.
- Paths can be absolute or relative, and can use `.`, `..` and `~`.
- Signs that this shell does not have yet, for example `*`, `;`, `>` and `$`, give a message that names the sign. They are never ignored without a message.
- The shell always runs on the laptop. During a connection, `ls`, `cd`, `cat`, `grep` and `rm` work on the connected computer. `scan` always runs from the laptop.
- One connection can be open at a time. `connect` during a connection gives a message that tells the player to disconnect first.
- `scan` and `connect` to an address or a port that does not exist use their normal time and then give a message. This is not noisy.
- `disconnect` finishes immediately. It also stops each `get` that runs. A file arrives in `~/loot` only when its copy is complete.
- Tab completes a command, a file or a folder on the computer where the shell works. If there is more than one name, Tab completes the common part, and a second Tab lists the names.
- The up and down keys go through the last 200 commands. They stay after a restart of the mission, until the program closes. A player who found the password in an earlier try can use it again, because they also know it.
- The shell keeps the last 2,000 output lines. Page Up, Page Down and the mouse wheel move the view. A typed key or a new command moves it back to the newest line. New output does not move the view while the player reads older lines.
- Typed text comes from the text events of the system and not from key numbers, so each keyboard layout works.

### Computers, users and logs

- A computer has an address, a name, a tree of folders and files, users, and services on ports. Each file has text or only a size. `cat` and `grep` on a file with only a size give a message.
- A user has a name, possibly a password, a home folder, and a list of folders where they can read and a list where they can write. A command without the right gives a message and changes nothing.
- A service has a port, an invented name and version, and one of three ways in:
  - **Open to everybody:** `connect` needs no user, and the player is `guest`. This is normal use and not noisy.
  - **Login necessary:** `connect` needs a user and a password of the computer.
  - **Weak:** `connect` with the user `guest` works without a password, but it is noisy.
- Each new connection writes one new file in the log folder of the computer, with the time, the user and the address of the laptop. A scan, a wrong login and a disconnect write no log.
- All services, versions and weaknesses are invented. All addresses are from the ranges that are reserved for documentation ([RFC 5737](https://www.rfc-editor.org/rfc/rfc5737)), so an address in the game is never the address of a real computer.

### Trace

Each computer has its own trace with a start delay and a length. A trace moves only while a connection to its computer is open.

| State | How it starts | What happens |
| --- | --- | --- |
| Quiet | First connection | The start delay counts down. The screen shows that there is no trace. |
| Running | The delay is over, or a noisy command against this computer runs while the connection is open | The time left counts down. The shell shows one warning line. |
| Stopped | The connection closes | The delay or the time left stays as it is, and continues with the next connection to this computer. |
| Found | No time is left | The connection closes, all tasks stop, and the mission is lost. |

- The trace starts with speed 1. After the trace started, each new noisy command against its computer adds 0.5 to the speed, and the speed never goes down. A noisy command that starts the trace adds nothing. A noisy command also counts against a trace that started before and is stopped now.
- The clock on the screen shows the time left at the present speed. Thus the player sees immediately what the noise costs.
- A `scan` with no open connection to that computer does not start a trace. A player who scans first and connects later has an advantage, and `help scan` says this.
- A noisy command counts when it starts, not when it finishes. There are two special cases. A `connect` to a weak service counts when the connection opens. A `scan` that still runs when a connection to its computer opens counts at that moment.
- A wrong login never opens a connection, so it cannot start a trace. It makes a trace faster that started before.

### Mission

- The mission is one value: the computers with their files, users and services, the start numbers, the texts, and the goals. In this milestone, code makes this value. A file format for missions comes in milestone 2 and replaces only this part.
- The company is Marrowby Paper. It is invented. The game clock starts on Thursday 3 March 2005 at 23:40.

| Computer | Address | Services | Start delay | Trace length |
| --- | --- | --- | --- | --- |
| The laptop of the player | 198.51.100.7 | None | | |
| Web server of Marrowby Paper | 203.0.113.40 | 80, open to everybody | 120 s | 180 s |
| File server of Marrowby Paper | 203.0.113.41 | 21, weak: guest. 2210, login necessary | 45 s | 60 s |

| Work | Units | Time alone |
| --- | --- | --- |
| `scan` | 800 | 8 s |
| `connect` | 200 | 2 s |
| `get` of the target file (4,000 KB) | 4,000 | 40 s |

- **Goals, in this order:** the file `prices-2005.dat` is in `~/loot`; no log on the file server shows the address of the laptop; no connection is open. A goal has its mark when it and all goals before it are true. The mission is complete when all three are true.
- **The noisy way:** the guest of port 21 can read the target file and write in the log folder. The trace starts when the connection opens, and 60 seconds are left. The copy alone needs 40 seconds, so 20 seconds stay for everything else. The player must find the file fast, or look for the log while the copy runs in the background.
- **The quiet way:** an old note for new staff on the web server contains a user name and a password for port 2210. That user has the same two rights on the file server. The delay and the trace together give 105 seconds.
- The job text gives the addresses of the two servers and the address of the laptop, but not the ports, the note or the password.
- The first output line of a new game tells the player to type `help`.
- The mission must stay possible to complete. No user can delete the target file or the note. If the player deletes the file in `~/loot`, they can get it again.
- All numbers in this section are start values. They can change after people play the mission, without a change of this spec.

### Text

- All messages of the simulation, the help, the job and the words on the screen are in one English text file, with one `key = text` in each line and named places for values, for example `{file}`. The app reads the file and gives the texts to the simulation at the start.
- The names of the commands are the same in all languages and are not in the text file. The content of the files on the fake computers is part of the mission.
- A key with no text shows the key, and the program writes a warning.

### Screen

- One screen has these areas: a top bar with the name and the address of the laptop and the game clock, the shell panel on the left, the trace panel on the top right, the job panel on the bottom right, and the city behind all of them. There is no row of buttons, no money and no place name, because these parts do not exist yet.
- The city is one still picture of invented streets at night, with a river and a lake. A script in the repository draws it, so everybody can make it again. It is test content with an invented place. The README then says that the repository has a small set of test content, and that the content of the sold game is not in it.
- When a connection is open, a line along the streets goes from the player to the target, with a name at each end. During a trace, the line becomes red from the target to the player. The red part has the same share as the bar in the trace panel. The line is a small number of rotated boxes in the UI document, because Rakit UI has no `<svg>` and no `<canvas>`.
- The trace panel has three forms: "no trace", the clock with the bar, and the clock with the bar and the word "stopped" after a disconnect.
- The end screens are panels in front of the shell. The Enter key starts the mission again, but only one second after the panel opens, so that a player who types does not close it by accident.
  - **Found:** what started the trace (the time or a noisy command), how many noisy commands made it faster, and the last goal that was not done.
  - **Complete:** the time that the player used, and if a trace started or not.
- Colors: background `#130e16`, text `#f3e9dc`, output `#dccfd2`, dim `#927f8b`, prompt `#8fd6cf`, warning `#ffb566`, address in the top bar `#e9b98a`, typed command white, trace `#ff5a3c`, route `#96eee4`, accent `#ff9a3c`.
- Fonts: IBM Plex Mono (Regular, SemiBold) for the shell, Barlow (Medium) for text, and Barlow Condensed (Medium, SemiBold) for titles and labels. The five font files go into the repository without a change, each family with its license text (SIL Open Font License 1.1). A license file lists them.
- The UI gets only the output lines that are visible, never the full list. A long list is a known slow case of Rakit UI ([benchmarks](https://github.com/rakithq/rakit-ui/blob/develop/docs/benchmarks.md)).
- The command line part holds the text and the caret. The text field of the UI library is not used, because it has no up and down keys.

### App

- The window opens with 1600x900 pixels. The player can change the size, down to 1280x720. F11 changes between window and full screen. All sizes on the screen follow the height of the window.
- The app reads the keys after it waits for the next picture of the window, not before. This makes the typing delay about one frame shorter.
- The app finds its files next to the program, not in the current folder. If a necessary file is missing or the graphics card cannot start, a message box names the problem, and the program ends with an error.
- Options of the program: `--version` writes the version and ends, `--screenshot FILE` saves a picture without a window, `--measure FILE` runs a fixed set of actions and writes the frame times. The present test of the version output uses `--version`.

### Speed targets

On a Linux laptop with integrated graphics, at 1920x1080:

| Target | Limit |
| --- | --- |
| Frame rate | 60 frames per second: 99 of 100 frames take less than 16.7 ms |
| Typed key | Visible in the next frame |
| Start | Less than 3 seconds to the first picture |
| Memory | Less than 300 MB |

## Testing Decisions

- **A good test plays.** It types commands, moves the time and reads what a player can see. It does not look at the inner parts of the simulation, so the code can change without a change of the tests.
- **The main seam is the interface of the simulation.** All rules in this spec have tests there: run a line, advance the time, read the result.
- **Three smaller seams** cover what the simulation cannot show: the command line part alone (edit, old commands, wrapping, scrolling), the screen with the real UI documents but no window and no graphics card, and the options of the program.
- **Mission tests:** one test completes the mission in the noisy way and one in the quiet way, each with the real first mission. One test loses because it stays too long, and then starts again and wins. One test disconnects with a log left behind, connects again and completes the mission. Each mission test also waits as long as a person needs to type each command, at a slow and a fixed rate, and the quiet way must succeed at that rate.
- **Time tests:** the same commands with steps of 1, 16 and 250 milliseconds give the same output and the same result. Two runs with the same input give the same output.
- **Trace tests:** the delay, the immediate start after noise, a scan that runs while the connection opens, a wrong login, the speed after more noise, the stop, the continuation, and the last step where a task and the trace end together.
- **Task tests:** equal shares, `first`, a task that finishes and gives its speed back, Ctrl+C, and `wait` with each reason to stop early.
- **Error tests:** each command with missing, wrong and too many values, a file without the right to read or delete it, and each sign that the shell does not have. A test with 10,000 random lines checks that the simulation never crashes.
- **Text test:** each key that the code uses is in the text file, and each key in the file is used.
- **Address test:** each address in the mission is from a range that is reserved for documentation.
- **Include test:** the present test of the include script gets one accepted and one refused example for each part.
- **By hand, on Windows and Linux:** play the mission in both ways, change the window size, use the full screen, and type with a keyboard layout that is not US English.
- **Speed:** the `--measure` run on the laptop, with typing, new output in each frame, scrolling and a running trace. The numbers go into a benchmark document.
- **Prior art:** the version test and the test of the include script in this repository. For the screen without a window and for the options, the game tests and the option tests of [Insert Beat](https://github.com/rakithq/insert-beat).
- **CI:** all tests run on Windows and Linux. A job without SDL3 builds and tests the three parts that do not need it.

## Out of Scope

- Scripts, variables, `if`, loops, a script editor, and more than one command in a line except pipes (milestone 2).
- Relays, more weaknesses, tools against a login, and computers that learn from an attack (milestone 2).
- Saved games and the file format for missions (milestone 2).
- Real maps, places, people, mail, money and a shop.
- A result after a failure other than the restart, for example loss of money or trust.
- Sound and music.
- Commands to stop a background task, to write or copy files on a computer, and to send a file to a computer.
- Selection of text, copy and paste, and the input window for languages such as Japanese.
- A settings screen, a menu, a gamepad and a second language.
- A public download.

## Further Notes

### First measurements

These numbers are from Rakit UI 0.5.0 with a shell screen of this size, on a Windows PC with a separate graphics card, at 1920x1080.

| What | Result |
| --- | --- |
| One frame, only the visible lines | About 2 ms |
| One frame, all 2,000 lines | 93 ms |
| Typed key | 200 of 200 keys visible in the next frame |
| Typing delay, keys read after the wait for the window | 10 ms in the middle, not 25 ms |
| First picture | After about 0.5 seconds |
| Memory | About 120 MB |

There are no numbers yet for a laptop with integrated graphics, and none for a line on the city that changes in each frame. Measure both early. If the line is too slow, change it only when it moves by one pixel or more.

### Order of the work

The first change is a thin path through all parts: a window with a plain shell panel, where the player types `ls` and the simulation answers with the files of the laptop. It adds the libraries, the fonts, the text file and the include lists, so later changes can be small. After that, the rules and the look can grow at the same time, because the interface of the simulation is between them. The trace and the mission come last.

### Words

The first change also adds a glossary with these words: simulation, computer, shell, command, task, connection, service, weakness, noisy, log, trace, start delay, mission, goal.

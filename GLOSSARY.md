# Glossary

The words of the game. Code, tests and documents use each word only with this meaning.

| Word | Meaning |
| --- | --- |
| **simulation** | The part of the program that has all rules of the game. It knows no window, no file and no clock of the system. |
| **computer** | A fake computer in the simulation, with an address, a name, files, users and services. The computer of the player is the **laptop**. |
| **user** | A person with an account on a computer, with a name, a home folder and rights. |
| **right** | What a user can do in a folder and in all that is in it: read, or write. To delete a file, the user needs both. |
| **shell** | The small language that the player types on the laptop. It looks like a Linux shell, but it is a language of its own. |
| **command** | One word of the shell that does something, for example `ls`, with the values after it. |
| **pipe** | The sign `\|` between two commands. It sends the output of the first one to the second one. |
| **command line** | The line that the player types and edits. It gives the finished line to the shell. |
| **caret** | The place in the command line where the next typed character goes. |
| **old command** | A line that the player entered before. The command line keeps the last 200. |
| **task** | The work of a slow command: `scan`, `connect` or `get`. It takes game time, and all tasks share the speed of the laptop. |
| **background** | A task in the background leaves the prompt free. It has a number, and its line ends with `&`. |
| **share** | A part of the speed of the laptop. Each task has one share. After `first`, one task has three. |
| **step** | 10 milliseconds of game time. All that needs time moves in full steps. |
| **connection** | An open way from the laptop to one other computer. Only one can be open at a time. |
| **port** | A number on a computer. The player connects to one port, and the service that waits there opens the way in. |
| **service** | A program on a computer that waits on a port. It has a name, a version and one way in. |
| **login** | The name of a user and the password, which the player types to enter a computer as this user. |
| **weakness** | An error in a service that lets a player in without a password. All weaknesses are invented. |
| **noisy** | A noisy command can be seen by the people who protect a computer. It starts a trace, or makes a trace faster. These are `scan`, a connection through a weakness, and a wrong login. |
| **log** | A file that a computer writes for each new connection. It shows the time, the user and the address. |
| **trace** | The search for the player that starts from a computer. When it has no time left, it finds the player, and the mission is lost. |
| **route** | The line on the city from the player to the connected computer. It becomes red from the target to the player, as far as the trace is. |
| **start delay** | The time between the first connection to a computer and the start of its trace, when the player makes no noise. |
| **mission** | The value that describes one job: the computers, the start numbers, the texts and the goals. |
| **job** | What the player reads about a mission: its title, its text and its goals. |
| **goal** | One thing that must be true to complete a mission. The goals of a mission have an order. A goal is done when it and all goals before it are true. |
| **end screen** | The panel in front of the shell when the mission is complete or lost. |
| **restart** | A new start of the same mission with the same values. The old commands stay. |

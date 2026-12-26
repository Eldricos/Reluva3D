# Carmen Sandiego: the rooms of Acme's building

> **Status:** done · **Code:** `src/engines/carmen/game/rooms.cpp`, `src/engines/carmen/game/roster.cpp`, `src/engines/carmen/game/agency.cpp` · **Checked against:** the original, version 1.1, in DOSBox · **Confidence:** confirmed unless marked

## Overview

Behind the [lift's](lift.md) doors: Personnel, where an agent is hired; a
desk on each of floors 2 to 5, where one signs in; the records, with all the
agents; and the Lab, the Lounge and the Hall of Fame, to look at. Whoever
signs in is given a [Chronoskimmer](chronoskimmer.md) and goes to work.

## How it works

From 0444:0511 for the signs and the records, and 0444:0550 for the doors.
All the pictures are in `CAR4.DAT`.

| Floor | The door | The sign beside it |
|---|---|---|
| Basement | The records | |
| 2 | Personnel | Agent Brassey's desk |
| 3 | The Lab | Big Ed's desk |
| 4 | The Lounge | Sam Wray's desk |
| 5 | The Hall of Fame | Ron Roberts's desk |

Each comes up on black, in the usual [five passes](screen.md#changing-the-picture),
and goes back to the lift at the same floor with its doors open.

### Which floor an agent belongs to

By rank, two to a floor but for the first (0444:0f52):

| Rank | 0 | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|---|
| Floor | 2 | 3 | 3 | 4 | 4 | 5 | 5 |

The ranks' names are the strings of [text](../formats/text.md) 8003.

### A desk

By 0444:0cf0. The floor's agent is one of pictures 72 to 75, in bank 4,
with its foot at the screen's and its middle 72 pixels from the left. What
they say is in a bubble over them, a key or a click at a time.

- **With no agents of that floor,** they send the player away, and it's
  back to the lift.
- **Otherwise** they greet, then say what someone who isn't on the list
  should do, in three bubbles, and show the duty roster.
- **Someone just hired** gets one bubble instead, and no duty roster.
- **Then** they hand over the Chronoskimmer, calling the agent by rank and
  name.

An agent whose name starts with a developer's [shortcut](#the-form) can be
hired to a higher floor, and is still sent to the desk on floor 2. If
nobody belongs there, that desk sends them away *(confirmed)*.

### The duty roster

By 0444:0bb1. A board with a sheet of paper on it: the board is colour 10
of the lift's set of pictures, the sheet colour 4, and the clip at its top
picture 19 of that set. Its title is in black, with the same in red a pixel
up and to the left.

It has 24 lines in two columns of 12, for the most agents there can be, and
the floor's agents are on them in the roster's order. The arrow keys go to
every line, Up and Down within a column and Left and Right between them;
Enter or a click on one without a name only [beeps](sound.md#the-programs-own-beep).
Esc goes back to the lift. The bubble beside it says how to choose, one way
for the mouse and another for the keyboard.

### Personnel

By 07cf:0006. Diane is picture 71, in bank 5.

- **She welcomes the player,** then says a word about the work, and the
  form comes up.
- **With 24 agents on the roster** she says there's no room for more, and
  the [roster's window](#the-rosters-window) comes up instead. If someone
  was struck off there, she brings the form; otherwise it's back to the
  lift.
- **Once it's signed** the agent is on the roster, whose file is written at
  once. She's glad to have them, and sends them to the desk on this floor,
  which comes up by itself.

### The form

By 07cf:01a3, and 07cf:03d1 for the name. A white sheet with a grey shadow a
pixel to the right and down, a heading, a line for the name, which is
[typed](screen.md#typing), and what's signed.

- **The name** has 19 characters at most, or what fits on its line.
  Spaces at either end go, and the first letter is made a capital; the rest
  stays as it's typed.
- **No name, or Esc,** goes back to the lift.
- **The name of an agent there is,** capitals or not: Diane says it's on
  file, with their rank and which agent's desk to go to, and it's back to
  the lift.
- **The name of a suspect,** or one of two others the program holds
  (DS:35b8, DS:35c1), or one in the Hall of Fame: she says why that won't
  do, and the form stays for another.
- **The developers' shortcut,** `lkg` and a figure from 1 to 7, makes an
  agent of that rank with one case to go to the next (07cf:0325): 5, 14, 24,
  34, 49 or 79 solved. 7 gives rank 6 with 69.

### The roster's window

By 0349:0a3c, in a [window](screen.md#windows) of its own from (16, 26) to
(308, 162). It has a row for each agent, eight to a page: the name, with a
mark if they've saved a case; the rank; how many cases; and their floor.
One row is chosen, shown in the reverse of its colours. With more than eight
agents the title has the page's number too.

| Button | Key | What it does |
|---|---|---|
| PgUp, PgDn | Page Up, Page Down | Goes to the page before or after, at its first row; beeps if there's none |
| Delete | Delete | Strikes the agent off, without asking |
| Done | Esc | Leaves |

- **Up and Down** choose a row, round from the last to the first. **Left,
  Right, Space and Tab** go round the buttons, the pointer with them, and
  start at Done. **A click** chooses a row or presses a button; anywhere
  else it beeps (0349:0f44).
- **As an agent goes,** their row flashes six times, ever faster, from 6
  ticks to 1 (0857:0b01), and the roster is written. A second later the
  rest close up. If a page's last goes, it's the last row of the page
  before.
- **Anyone can be struck off,** someone just hired whom the desk sent away
  too *(confirmed)*. There's a beep for whoever is signed in (DS:5100), but
  nobody ever is while the window's up: they sign in on a duty roster, and
  are signed out before they're back in the building.
- **With nobody on the roster** it says so, with no buttons, and leaves at
  any key. It's the same once the last has gone.

### The Lab and the Lounge

By 0444:0644. An [animation](../formats/program.md#animations) from the
program, with set 200's pictures for the Lab and 220's for the Lounge, then a line of text for
216 ticks (three seconds). Then it's back to the lift.

- **The Lab** has one, and one of the sayings of text 7050.
- **The Lounge** has a drinks machine that takes two coins and does one of
  three things, by chance: fills a cup, knocks it over and pours all the
  same, or gives nothing. It has the sayings of text 7051, 7052 or 7053 to
  go with each.

### The Hall of Fame

By 0349:03c9. Set 240's picture, with the names on it in the order they
came, two to a line and each with a black shadow, and its
[tune](sound.md#what-plays-when). With none, it says so, and there's no
tune. Any key or click leaves.

## In Reluva

`Rooms` has the desks, Personnel and the scenes; `RosterWindow` the window;
and `Agency` the agents and the Hall of Fame, with their
[files](../formats/saves.md).

- **A roster that can't be written** is told of in a message, and the agent
  can go on until the game is left. One that can't be read stops the game
  from starting, with its name, so that nothing is written over it.
- **Page Up, Page Down and Delete** are in Game Controls like the rest. A
  controller has the window's buttons to press instead.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above, and
  its three files as it wrote them.
- **How it was checked:** the original was played in DOSBox with an empty
  roster, one of 12 agents of every rank, and a full one, by mouse and by
  keys, and photographed over 500 times. The same was done in Reluva. Every room,
  bubble, duty roster, page of the window, step of the form and scene seen
  is equal to its photograph, pixel for pixel and colour for colour, but
  where the original's own run differed: another saying, another moment of
  the typing's blinking `_`, or the pointer in another place.
- **Its sounds** were compared too
  ([sound.md](sound.md#sources-and-checks)).
- `carmen.gamedata.building` plays through all of it, and leaves and starts
  again in between ([TESTING.md](../TESTING.md#the-game-files-test)).

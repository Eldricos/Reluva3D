# Paganitzu: the rooms' own events

> **Status:** done · **Code:** `src/engines/paganitzu/part1/room_events.cpp`, `src/engines/paganitzu/part2/room_events.cpp`, `src/engines/paganitzu/part2/hint_scene.cpp`, `src/engines/paganitzu/part2/dream.cpp`, `src/engines/paganitzu/part3/room_events.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Some rooms do something of their own: a hint as they start, a hidden
inscription, a pipe that breaks. The game looks for these at the end of each
[pass](game-loop.md#a-pass-and-its-two-halves), by the room's number, from
`0000:0c63` on in Part 1, `0000:120c` in Part 2 and `0000:1154` in Part 3. Cells
are counted from 1 at the top left, 16 to a row. Addresses are in Part 1's
`paga1.002`, 1.01, but in the sections on Parts 2 and 3, whose own are in
`paga2.002` and `paga3.002`. Messages' numbers are those of the
[messages](../formats/messages.md), as `reluva-tool paganitzu text` prints them.

## How it works

The first sections are Part 1's, and the last Part 3's.

### Hints

A box over the top of the room, until a key or 20 seconds, after the room's
first pass. Each is shown again when the room is.

| Room | What it shows |
|---|---|
| 1 | Message 62 |
| 4, 5 | Two texts that are in the program, not in the messages: how to trap a spider, and what a boulder does to water |
| 7 | Message 65, then 68 |
| 11 | Message 71 |
| 17 | Message 83 |
| 19 | Message 89 |

### Inscriptions

At `0000:6c60`. Al on one of these cells, as a pass ends, finds an
inscription: message 93 and the room's own, under a picture, until a key.
It's worth 500 points, and more in three rooms. Each works once from the
room's start.

| Room | Cell | Message | And |
|---|---|---|---|
| 1 | 117 | 96 | |
| 2 | 105 | 99 | |
| 4 | 84 | 419 | |
| 7 | 24 | 103 | |
| 8 | 48, 117, 145, 85 | 106, 109, 112, 115 | The cell becomes a wall (4), and Al is put on 47, 118, 146 or 84 |
| 11 | 110 | 117 | A life |
| 14 | 28 | 123 | Al's hair is a [wig](al.md#the-wig) from now on |
| 15 | 49 | 120 | Three lives |

Nothing remembers that an inscription was found, so a room started again
gives its points and lives again.

### Room 11: the gauntlet

As Al first comes to cell 18, the game remarks on his way there: messages 74
and 77 if cell 31, a gem as the room starts, is empty, or else 79. *(from the
code)*

### Room 14: the wig

After the inscription, message 80 comes up. As Al then steps to cell 29, the
wig flies off to cell 28, and message 82 follows.

### Room 15: the pipe

Cell 156 is a pipe (19). A spider trapped beside it turns it into a gem, as
it does [any straight pipe](creatures.md#a-trapped-spider). The game then
breaks the pipe off: cell 155 becomes a pipe's end (27), 83 water of another
kind (35), and the water in cells 147 to 154, 131, 115 and 99 drains away.

### Room 16: the walls

- **Al on cell 69, 72, 75 or 78:** the wall two cells to his left slides
  over and crushes him.
- **A boulder on cell 66,** while 67 is a wall: the walls in cells 67, 70,
  73 and 76 slide two cells to the right, onto those four cells, the one in 79
  is drawn in, and the one in 26 goes too. The cells they leave are floor.

The slides take a few seconds, in which nothing else moves. The wall that
goes into the room's edge drags a copy of its first column along, a slip of the
program's (`0000:1a0b`).

### Room 17: the dark

The room starts dark: only Al is seen *(from the code)*. Once the wall in
cell 162 is gone (8, one that breaks), message 86 comes up, and the room is
lit and drawn.

### Room 19: the red C

When Al steps onto cell 86, message 91 comes up, once. It's missed if his step
there began in a pass's first half, as the cell then holds 67. In the original
it was missed in 6 tries of 8, by the moment the key was pressed.

### After room 20: Al's hair

If Al had the wig, or was bald, a text in the program tells that his hair is
restored, until a key or 15 seconds.

### Part 2's hints

At `0000:804e`. Each room has a cell that isn't marked. When Al is on it as a
pass ends, a skull in a wall talks to him, page after page, each until a key;
Esc leaves out the rest. The hint is worth 500 points, and is found once from
the room's start.

| Room | Cell | Room | Cell | Room | Cell | Room | Cell |
|---|---|---|---|---|---|---|---|
| 1 | 175 | 6 | 82 | 11 | 167 | 16 | 113 |
| 2 | 168 | 7 | 169 | 12 | 106 | 17 | 52 |
| 3 | 119 | 8 | 48 | 13 | 19 | 18 | 126 |
| 4 | 128 | 9 | 159 | 14 | 155 | 19 | 64 |
| 5 | 33 | 10 | 64 | 15 | 67 | 20 | 159 |

The panel is drawn again after it, but without the bonus, which shows when it
next falls (`0000:84f2`). A dead Al finds a hint all the same, if he died on its
cell.

### Part 2's levers

Levers without a burner work something else in five rooms. Levers are counted
from 1, by their place in the [list of their
kind](../formats/rooms.md#part-2s-things).

| Room | When | What happens |
|---|---|---|
| 6 (`1679`) | Levers 1 and 6 on the ceiling lean alike; they don't at first | A wall (4) closes cell 135 |
| 6 | The other of the two is moved as well | Nine wraiths come out of cell 23, one a pass |
| 11 (`1911`) | Lever 6 on the floor is up | Every gem in the room turns into a mask, once a game |
| 15 (`1a01`) | Lever 10 on the ceiling is up | The walls of two rows slide shut from the right, onto cells 100 and 116, and the first and seventh creatures are gone. Then comes [Al's dream](#als-dream), unless he goes to cell 106 before 121 |
| 16 (`333c`) | Lever 1 on the floor is down | Rubble turns into walls (1) |
| 16 | Lever 2 is down | Walls of kind 1 turn into rubble, and empty floor into boulders |
| 16 | Lever 6 is up | Amulets turn into boulders. If the way out is open by the next pass, boulders, floor and rubble all turn into gems, and from then on floor turns into a boulder as soon as it's empty |
| 16 | Lever 7 is up | Gems turn into walls (3), and boulders into walls (1) |
| 17 (`3525`) | Lever 6 on the floor is up | The way out is in cell 178 instead, shut, and a wall (2) in 176 |

Each happens once from the room's start, but for room 11's. What turns into
something else crackles first (`0000:a359`).

**Room 3** has a text on amulets, from the program, when Al first has one
(`0000:131a`). It stays until a key or 25 seconds.

### Al's dream

At `0000:1bbb`, in room 15. As Al comes to cell 121, behind the walls that have
slid, he slips, and his hat flies off. While he lies there a sign comes out of
the floor, a visitor climbs down, plays with the hat and leaves it, and the sign
sinks again. Al wakes and tells in three pages, of ten seconds each, what he
dreamt, while the visitor hops about; then it's gone, and he's in cell 120.

The room's creatures go on meanwhile. Esc ends it at any time, with the same
outcome. An amulet put down just before kills him in the middle of it *(from the
code)*.

### Part 3's events

None happens in [the other world](al.md#the-other-world), and but for those of
rooms 8, 15 and 20 none while the [curse](al.md#the-curse) lasts. Each message
stays until a key or 20 seconds, and the statue that speaks it glints
meanwhile: one of its two pictures is drawn as fast as the PC manages, each 1
time in 40 (`0000:8eb4`). At 8,000 cycles in DOSBox they change about every 30
ms, and Reluva keeps to that.

| Room | When | What happens |
|---|---|---|
| 1 (`1154`) | It starts | Message 251 |
| 1 | Al on cell 71 | 254 and 268, on one-way passages |
| 4 (`1434`) | Al on 104 or 105 | 285 and 290, on statues |
| 5 (`15c8`) | It starts | 295 |
| 5 | Al on 146 or 163 | 297 |
| 6 (`1827`) | Al has a red ball | 305 |
| 8 (`197d`) | It starts | 311 and 314 |
| 13 (`1ac8`) | Al on 164 for the second time, having left it | The walls in 83, 82 and 81 vanish, one after another. From 81 he goes to the other world |
| 14 (`1ce3`) | Al on 84, 99, 101 or 116 | 317, on the statue there |
| 14 | A loose empty statue on 61, after that | The ooze at the top runs out through the floor: 5 to 12 become walls (49), and 21 to 28 and 37 to 44 floor |
| 15 (`23b4`) | The way out is open | It goes to another empty cell every 15 passes, drawn by lot from cells 16 to 175 |
| 19 (`24c4`) | 173 holds nothing while 35 has its gem | From then on, 35 leads to the other world |
| 20 (`2537`) | From its start | [Its blocks move](#part-3s-last-room) |

Room 14's sleeping statue is on the page on [Al](al.md#the-curse).

### Part 3's last room

Room 20 has two halves.

**In the first** eight walls (49) move about, one in each row from the third to
the tenth. Every 14 passes each goes to another empty cell of its row, columns 3
to 14, drawn by lot: it shows there faintly after the tenth pass, more after the
twelfth, and the old one is gone after the fourteenth. The new place is shut
from the tenth on, and the old till the fourteenth.

**The row above Al** has its wall to one side of him: in the even ones of the
eight not to his left, and in the odd ones not to his right (`2568`). It lands
on anything there but a gem, so on Al's way too.

**Al on cell 163** once the way out is open: message 319, and the second half
starts, [room 29](../formats/rooms.md#layout) of the file, with 321. There cells
136 and 137 lead to the other world.

Al can also leave by either half's way out.

## In Reluva

Each part's `Rules::roomEvent` and what it calls, with `showHint` and `Dream`
for Part 2's scenes. Part 1's hints of rooms 4 and 5, the shut way out's, the
one on Al's hair, and in Part 2 the text on amulets and the dream's are the
[programs' own texts](../formats/programs.md).

**In Part 3's room 20** the last column, 14, will do for a wall that belongs to
the right of an Al who's further right still. The original looks for a place for
ever there, and hangs, seen in a run. Neither does a search end in the original
in a room without any place left; Reluva's gives up and leaves things where
they are. None of the game's rooms is so full.

A skull's page is turned by one press. In the original a key held down turns
page after page.

## Sources and checks

- **Where the facts come from:** each part's `.002` at the addresses above.
- **How it was checked:** each event but those marked was set off in the
  original from a made-up saved game, and the game it saved next compared with
  the rules here ([Part 1's
  TESTING.md](../games/paganitzu1/TESTING.md#against-the-original)). In Part 2,
  every lever of the table, room 3's text, the dream and all 20 hints were set
  off in both ([Part 2's
  TESTING.md](../games/paganitzu2/TESTING.md#against-the-original)). In Part 3,
  the events of rooms 13, 14 and 20 were set off in both, and the rooms with
  messages run ([Part 3's
  TESTING.md](../games/paganitzu3/TESTING.md#against-the-original)).

## Open questions

None.

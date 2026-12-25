# Paganitzu: the rooms' own events

> **Status:** partial · **Code:** `src/engines/paganitzu/part1/room_events.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Some rooms do something of their own: a hint as they start, a hidden
inscription, a pipe that breaks. The game looks for these at the end of each
[pass](game-loop.md#a-pass-and-its-two-halves), from `0000:0c63` on, by the
room's number. Cells are counted from 1 at the top left, 16 to a row.
Addresses are in Part 1's `paga1.002`, 1.01, and messages' numbers those of
the [messages](../formats/messages.md), as `reluva-tool paganitzu text`
prints them.

## How it works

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
there began in a pass's first half, as the cell then holds 67. *(from the
code)*

### After room 20: Al's hair

If Al had the wig, or was bald, a text in the program tells that his hair is
restored, until a key or 15 seconds. *(from the code)*

## In Reluva

`Rules::roomEvent` and what it calls. The hints of rooms 4 and 5, the shut
way out's and the one on Al's hair are the
[program's own texts](../formats/programs.md).

## Sources and checks

- **Where the facts come from:** `paga1.002` at the addresses above.
- **How it was checked:** each event but those marked was set off in the
  original from a made-up saved game, and the game it saved next compared
  with the rules here
  ([Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original)).

## Open questions

- Parts 2 and 3: this page is Part 1's. They come in phases 6 and 7 of
  [the plan](../PLAN.md#phases).

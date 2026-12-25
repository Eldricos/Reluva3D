# Paganitzu: a room, from its start to its end

> **Status:** partial · **Code:** none yet · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

A room starts, runs in steps of about a ninth of a second, and ends as Al
leaves it, dies or is given up. The puzzles rest on what moves when, so the
order below matters as much as the rules do. Addresses are in Part 1's
`paga1.002`, 1.01; the numbers of things are those of the
[rooms](../formats/rooms.md#part-1s-things).

## How it works

### Starting a room

At `0000:04d2`, each time a room begins, whether new or again:

1. The bonus is set to 501 and one is taken off at once: 500. The keys to
   find, the lists below and the pads are cleared.
2. The old room is taken away, a cell at a time, in the opposite of the
   order a room appears in *(from the code)*.
3. The room's cells are copied from the [rooms file](../formats/rooms.md).
   Room 17 starts dark. If the wig lay somewhere, it's put back there (48).
4. The cells are gone through **in the order of the rooms file's table 21**,
   not from the top left. Each is drawn, and what's in it is noted: a key
   counts as one to find; gems, and water with the ends of its pipes, go in
   lists for show; spiders, spikes and snakes are numbered; the two pads
   of each pair are noted and taken out of the room.
5. The creatures take three half steps before Al is there to play.
6. Al appears in a puff of dust, looking right.

As the creatures' numbers come from table 21's order, so does which of them
moves first.

### A pass, and its two halves

The game (`0000:0b23`) goes round in passes, each of two halves:

| | First half | Second half |
|---|---|---|
| 1 | One more pass is counted for the bonus | |
| 2 | Keys are looked at, and Al moves | The same |
| 3 | The creatures move, in the order of their numbers | The same |
| 4 | A gem may sparkle | The same |
| 5 | Waits | Waits, while the water flows |
| 6 | | Every third pass, the bonus loses 1 |
| 7 | | The room's own [events](room-events.md) |

- **A half lasts 2 ticks** of the PC's clock (18.2 a second), 0.11 seconds:
  each waits until BASIC's `TIMER` has moved on by at least 0.06, and it
  moves by 0.055 at a time. A pass is 4 ticks, and the bonus falls every 12.
- **Al and a spider take two halves a cell,** the first for going over and
  the second for arriving. A snake looks once a half, and spears rise a cell
  a half. So a spear goes twice as fast as Al.
- **A key pressed** counts only while it's held as a half starts. Al can
  start in either half, and so be half a step out of time with the spiders.
- **The cells change as a step starts,** not as it ends: from then on, Al or
  the spider is in the new cell for every rule.
- **While the creatures move, Al's cell holds 67.** It holds 47 from the
  start of his step until then.

### Dying

At `0000:284a`. Al's state becomes 100 and he can't move, but the creatures
go on, a half step every 2 ticks, and so do the gems and the water. Then:

- Enter, Space or F6 starts the room again, with one
  life less. The score stays.
- With no life left, "Game over" shows for a while, or until a key, and the
  title comes back.

F6 does the same while Al lives, for when he's shut in.

### Leaving

Al walks into the open way out (100). The points for the room are counted
([Score](score-and-lives.md#points-for-a-room)) and the next one starts.
After room 20 the ending follows: the game writes `-KSEND` and the score to
`PAGA1.TMP`, and starts `paga1.001`.

### Gems and water

For show only; neither changes a rule. *(from the code)*

- **Gems sparkle** (`0000:3e76`) at random: gems of the room's
  list, drawn by lot.
- **Water** (`0000:418b`) shows its tile and the one after it by turns, two
  cells of the list each time it's called. It's called as often as the
  processor manages within the second half, so a faster PC has faster water.

### What is random

Three things, all drawn from BASIC's generator *(from the code)*: the gems'
sparkling, the wig falling off ([Al](al.md#the-wig)) and the drops where
spikes have caught Al. **No creature moves at random:** the same keys at the
same halves give the same room.

## In Reluva

Not done yet: phase 4 of [the plan](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** `paga1.002` at the addresses above.
- **How it was checked:** the rules were written as a small model, apart
  from the engine, and compared with the original's
  [saved games](../formats/saves.md), all 815 words of each: see
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#the-rules-against-the-original).
  Each of the 20 rooms was started in both and left to run for 10 to 15
  passes, with no difference but the water's place in its list. The length
  of a half was measured from how far the bonus had fallen, at three speeds
  of processor.
- **The two releases:** the code of 1.02's game is 1.01's, byte for byte
  but for addresses and one test: in the dark room, 1.02 doesn't draw a
  boulder as it's pushed.

## Open questions

- Parts 2 and 3: this page is Part 1's. They come in phases 6 and 7 of
  [the plan](../PLAN.md#phases).

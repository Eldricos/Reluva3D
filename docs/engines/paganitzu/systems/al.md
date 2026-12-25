# Paganitzu: Al, and what he walks into

> **Status:** done · **Code:** `src/engines/paganitzu/game/part_rules.cpp`, `src/engines/paganitzu/part1/rules.cpp`, `src/engines/paganitzu/part2/rules.cpp`, `src/engines/paganitzu/part3/rules.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Al goes a cell at a time, up, down, left or right. What's in the cell he
goes for decides what happens. That's the same in the three parts, but for the
things there are. Addresses are in Part 1's `paga1.002`, 1.01, but in the
sections on Parts 2 and 3, whose own are in `paga2.002` and `paga3.002`. The
numbers of things are those of the
[rooms](../formats/rooms.md#part-1s-things).

## How it works

### Which way

At `0000:298b`, once in each half of [a
pass](game-loop.md#a-pass-and-its-two-halves) that doesn't find him half way. If
several arrows are held, the first of Up, Down, Right, Left counts; on the
[joystick](menu.md#the-joystick), the first of left, right, up, down. Left and
right also turn the way he looks, which stays as he goes up or down.

A step can't be taken back: once begun, its second half follows whatever is
held.

### What's in the way

In Part 1, at `0000:3584`, for the cell he goes for:

| It holds | What happens |
|---|---|
| 0, 46 | He goes there. Rubble is trodden away, and stops only spiders, boulders, spears and a snake's sight |
| 1 to 4, 13 to 37, 45 | Nothing: walls, pipes, water, and 45, a wall that isn't drawn |
| 5, 6 | The wall breaks and leaves a gem. He stays |
| 7, 8 | The wall breaks and leaves nothing. He stays |
| 9 | The key is his, for 10 points. The last one [opens the way out](#keys-and-the-way-out) |
| 10 | The gem is his, for 50 points |
| 11 | The boulder is [pushed](#boulders), if it can be |
| 42 | The way out is shut: a message says how many keys are left, until a key or 16 seconds |
| 48 | The [wig](#the-wig) is his, for 500 points |
| 100 | He [leaves the room](game-loop.md#leaving) |
| Anything else | Nothing: spiders, spikes, spears and snakes stop him |

Nothing looks at the ends of the rows: a step right from column 16 leads
to column 1 of the next row. No room lets him do it, as walls are in the
way.

### Boulders

At `0000:44d1`. A boulder moves one cell, and Al with it, if the cell behind
it, two on from Al, is from 2 to 191 and holds:

- **0:** the boulder goes there.
- **Water** (29 to 37), from cell 17 to 175, so not in the top or bottom
  row: the boulder is gone, and the water becomes floor (0). In the first
  and last columns it stays water, and the boulder is gone all the same.

Two boulders in a row don't move, nor does one against a gem, a key or
rubble. If a creature is noted in that cell though it holds 0, Al steps on
the spot and the boulder stays *(from the code)*.

### Keys and the way out

At `0000:669c`. Each room counts its keys as it starts. As the last is
taken, the way out's cell turns from 42 to 100, and it opens. In room 1 an
arrow then flashes by it, if the cell above it is empty *(from the code)*.

### Pads

Numbers 71 to 82 are pads that aren't drawn, in pairs. In rooms 8 (twelve
pairs), 9, 14 and 18 (one each), Al on one of a pair, as a pass ends, is
moved to the other at once, in a puff of dust. It doesn't work again until
he has tried to move.

A pair's first pad is the one table 21 of the rooms file comes to first.
What a pad's cell holds doesn't matter, so a boulder may lie on one *(from
the code)*.

### The wig

In room 14 an inscription curses Al with baldness, and his red hair is a wig
from then on.

- **It flies off** as he goes on from the inscription, to cell 28, and lies
  there (48). Al is bald until he takes it.
- **It falls off again,** once taken: with each step to the right, if the
  cell behind him is empty, 1 time in 75 *(from the code)*. It stays in the
  cell behind.
- **A room started again** has it where it lay.
- **As he leaves a room** he has it on again, wherever it was.

### Part 2's things

At `0000:3dcb`. Al steps, keys count and the way out opens as in Part 1. For the
cell he goes for:

| It holds | What happens |
|---|---|
| 0, 26 | He goes there. Rubble is trodden away |
| 1 to 4, 17 to 25, 32, 33, 40, 44 to 53, 68 to 77, 88 to 91 | Nothing: walls, lava, a crawler, a wraith, burners, a sign |
| 5 to 12 | The wall breaks and leaves a gem (5, 9), a key (6, 10), an amulet (7, 11) or a mask (8, 12). He stays |
| 13 to 16 | The wall breaks and leaves nothing. He stays |
| 27 | The gem is his, for 50 points |
| 28 | The key is his, for 10 |
| 29, 36 | The [amulet](#part-2s-amulets) is his, for 20 |
| 30 | The mask is his, and a life |
| 31 | The boulder is pushed, if it can be |
| 54 to 63, 78 to 87 | The [lever](creatures.md#burners-and-levers) moves. He stays |
| 64, 65 | The way out is shut: a message says so, until a key or 16 seconds |
| 100 | He leaves the room |

**A key in a wall** counts among the room's keys from its start.

**Boulders** (`0000:71c7`) move as in Part 1, with lava in place of water. Lava
swallows a boulder and **stays lava** (`0000:4214`), so there's no bridging it.

### Part 2's amulets

At `0000:37e2` and `0000:696c`. Al carries any number of them, shown in a column
at the right edge of the screen, and loses them as he leaves the room or dies.
Enter or Space puts one down in the cell he's in, if he isn't half way through
a step and no other lies in the room.

- **It lies for 2 seconds,** and blinks for the second of them. Al walks on
  meanwhile, and nothing is stopped by it.
- **It goes off** (`0000:6a61`) and clears its cell and the eight around it, but
  only of what holds 0, 5 to 16 or 26 to 31: walls that break, rubble, gems,
  keys, amulets, masks and boulders. What was in the walls is lost, keys too,
  and their count stays, so the way out can't open any more.
- **It kills Al** if he's in one of the nine.
- **Another amulet lying among them** goes off next. If there are several, only
  the last does, counted from the top left.
- **One with a wraith in it** (36) looks and counts as any other. The first
  that goes off after it's taken lets a [wraith](creatures.md#wraiths) out in
  its cell. One left lying isn't cleared by another.

### Part 3's things

At `0000:3617` and on. Al steps as in the other parts. The room's gems take the
place of keys: the panel counts them, and the last one opens the way out. For
the cell he goes for:

| It holds | What happens |
|---|---|
| 0, 50 | He goes there. Rubble is trodden away |
| 1 to 19, 49 | Nothing: walls and vines |
| 20 to 28 | Nothing, or, if he has a red ball, the ooze is gone and the ball with it. He stays |
| 29 | The gem is his, for 30 points, or 50 in [the other world](#the-other-world) |
| 30 | The boulder is pushed, if it can be |
| 31 | The way out is shut: a message says so, until a key or 15 seconds |
| 32, 52 | A statue with a red ball. He takes it, if he has no ball yet, and stays |
| 33, 53 | The same with a blue ball |
| 34 to 37 | A [one-way passage](#one-way-passages) |
| 51 | A statue left without its ball: nothing, but in [room 14](room-events.md#part-3s-events) |
| 54 | A loose one is [pushed](#statues), if it can be |
| 90 to 100 | He leaves the room |

**Boulders** (`6bb2`) go only onto floor or into a one-way passage from a side
that lets them in, and never into ooze.

**A ball** is shown on the panel. He has one at a time, and loses it as he
leaves the room or dies. A statue whose ball is taken holds 51 if it was 32 or
33, and 54 if it was 52 or 53.

### One-way passages

Statues that can be walked through from three sides. Each bars one:

| Number | Way it points | Can't be entered by a step |
|---|---|---|
| 34 | Up | Down |
| 35 | Left | Right |
| 36 | Down | Up |
| 37 | Right | Left |

- **Turned with the blue ball.** Going at the barred side with one, he uses it
  up, and the passage turns a quarter to the right.
- **With something in it** its cell holds that. Once that has gone and the cell
  holds 0, the passage is there again, at the creatures' next turn (`4a6f`).
  Creatures take it for a wall, but pass while its cell holds 0.

### Statues

At `6e27`. A loose empty statue (54) goes a cell on if there's floor, and Al
with it. If it then stands beside another statue, above, below, left or right,
**they break**: it and all those beside it are gone (`714e`). That goes for the
way out's as well (31, while it's shut), which can't open any more; but its cell
is then a way to the other world.

### The other world

Each room has one, with gems and devils of its own:
[another set of cells](../formats/rooms.md#layout). Al goes there (`8fd5`)

- from any room, by the cell of the way out once its statue is broken;
- in rooms 13, 19 and 20, by [a cell of theirs](room-events.md#part-3s-events).

**Its last gem** wins it (`93c9`): three lives, the
[points](score-and-lives.md#points-for-a-room) for it, and the next room.
**Anything else** ends in the room he came from, which starts again, at no cost:
a [devil](creatures.md#devils) beside him, or F6.

### The curse

In room 14, going at the sleeping statue (51) twice makes it mutter, and the
third time it wakes (`419b`), and curses Al for the rest of the game. No other
way leads to it, so a game may go without.

- **It strikes at once,** and later by chance, 1 in 260 at the end of each half
  step, not in the other world.
- **While it lasts** Al is a devil. An arrow moves him not that way but to any
  empty cell or free one-way passage, drawn by lot from cells 16 to 175
  (`3617`). Shooters don't see him and worms don't push him.
- **It lets go** after 100 half steps, and comes again.
- **As a room starts** he's himself.

## In Reluva

`PartRules::alTurn` and what it calls, with each part's `Rules::meet`. Which way
he's to go comes from [Game Controls](menu.md#in-reluva): the arrows, or a
controller's stick or pad. A pad whose room has no other one does nothing; none
of the game's rooms has such a pad.

`Rules::useThing` puts an amulet down, and `Rules::amuletTurn` has it go off.
At the room's edge it stops at the edge: the original clears cells past it, in
other variables *(from the code)*.

**Of Part 3** three slips are left out:

- **A half step lost.** When the curse strikes Al half way through a step, the
  original skips his next turn as well.
- **Stray tiles** where a boulder is pushed onto a cell whose ooze is gone: the
  original goes on drawing ooze there.
- **A dead Al** on the open way out's cell, or one that leads to the other
  world, stays dead here. The original takes him along *(from the code)*.

## Sources and checks

- **Where the facts come from:** each part's `.002` at the addresses above.
- **How it was checked:** made-up rooms, with each number of the table in Al's
  way, were played with the same keys in the original and in a model of these
  rules, and the saved games compared ([Part 1's
  TESTING.md](../games/paganitzu1/TESTING.md#against-the-original)). The same
  was done with Part 2's, its boulders and amulets, against the engine itself
  ([Part 2's TESTING.md](../games/paganitzu2/TESTING.md#against-the-original)).
  Walking off the top of a made-up room stops the original with an error.
- **Part 3's** things, balls, passages, statues, the other world and the curse
  were compared likewise ([Part 3's
  TESTING.md](../games/paganitzu3/TESTING.md#against-the-original)).

## Open questions

None.

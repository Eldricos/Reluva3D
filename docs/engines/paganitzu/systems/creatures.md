# Paganitzu: creatures

> **Status:** partial · **Code:** `src/engines/paganitzu/part1/creatures.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Part 1 has three: spiders that follow walls, snakes that shoot along their
row, and spikes that shoot up from the floor. None moves at random. All take
their turn at `0000:4965`, in the order of their numbers, once in each half
of [a pass](game-loop.md#a-pass-and-its-two-halves). Addresses are in Part
1's `paga1.002`, 1.01.

## How it works

### Spiders

At `0000:4a45`. A spider has a way it goes, and a side it turns to. Its
number in the rooms file gives both as it starts:

| Number | Goes | Turns to |
|---|---|---|
| 38 | Right | Down |
| 39 | Right | Up |
| 40 | Left | Up |
| 41 | Left | Down |

A step takes two halves. At the start of one it takes the first of these
that holds, where only a cell with 0 is open:

1. The cell on its side is open: it turns there. Its new side is the
   opposite of the way it went.
2. The cell ahead is open: it goes on.
3. The cell on its other side is open: it turns there. Its new side is the
   way it went.
4. All four cells around it are shut: it's [trapped](#a-trapped-spider).
5. Only the way back is open: it turns round, its side with it, and stays
   where it is for this half.

So it keeps to the wall on its side. In the open it goes round in a square
of four cells.

**It kills Al** if he's in its cell or in one of the four next to it, looked
at after it has turned and before it goes. Turning round (5) it doesn't
look. In the last and first columns, "next to it" is also the first or last
of the next row *(from the code)*. Al may therefore cross a spider's path,
if no spider starts a step while he's beside it.

### A trapped spider

At `0000:60b8`. The spider is gone, and leaves a gem in its cell. Each of the
four cells around it becomes a gem too, if it held 0, a boulder (11), rubble
(46) or a straight pipe (19, 20). That's worth 100 points.

Anything shuts a spider in: walls, boulders, rubble, gems, keys, water, and
Al himself, whom a spider shut in all round doesn't kill *(from the code)*.

### Snakes

At `0000:59b2`, its shot at `0000:5dc2`. A snake stays where it is and turns to
Al's side. If Al is in its row with only empty cells (0) between them, it spits
at once: he turns to stone and crumbles. Only something in between saves him.

### Spikes

At `0000:51e2`. Spikes stay in the floor until Al is above them, at any
height, with only empty cells between. Then a spear rises, a cell each half:

- **The cell it leaves** holds its shaft (49), and the cell of its point 43.
- **If it comes to Al's cell,** he's run through, and carried up as far as
  the cells are empty.
- **If it comes to anything else** that isn't empty, it stops there, for
  good. The shaft stays, and stops Al, boulders and spiders as a wall does.

Al walks on as it rises, at half its speed. Going across the column without
stopping, he's killed by spikes one or two rows below, and gets past those
three or more below.

## In Reluva

`Rules::creaturesTurn` and what it calls. It leaves out the
[hang](#slips-in-the-original): once a spear has taken Al, no other does. A
spider can't leave the room, as what's outside counts as wall.

## Sources and checks

- **Where the facts come from:** `paga1.002` at the addresses above. The
  spider's part was read twice, once from its instructions.
- **How it was checked:** all 20 rooms as they start, and made-up rooms with
  spiders in corridors, bends, dead ends and the open, trapped ones among
  every number they change, a snake, and spikes at 2, 3 and 8 rows, were run
  in the original and in a model of these rules, and the saved games compared
  ([Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original)).

### Slips in the original

- **It can hang.** If spikes catch Al from the row right below him, with
  something solid right above him, they catch him again in every half, and
  the game never looks at the keys. Seen in a made-up room. The rooms' own
  spikes all have two empty cells above, so it would take a boulder
  *(inferred)*.
- **A spider in the top or bottom row** isn't kept in the room: the first
  three tests look past its edge, at other variables. One that leaves stops
  the game with an error, seen in made-up rooms. The rooms' walls keep them in, but for room 5's pipes, if spiders were trapped against
  those of its top or bottom row *(inferred)*.
- **A test never holds:** one on a spider's way, which can't have the value
  it's compared with (`0000:4c9f`) *(from the code)*.

## Open questions

- Parts 2 and 3: this page is Part 1's. They come in phases 6 and 7 of
  [the plan](../PLAN.md#phases).

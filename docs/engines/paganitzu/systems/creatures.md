# Paganitzu: creatures

> **Status:** done · **Code:** `src/engines/paganitzu/part1/creatures.cpp`, `src/engines/paganitzu/part2/creatures.cpp`, `src/engines/paganitzu/part3/creatures.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Part 1 has three: spiders that follow walls, snakes that shoot along their
row, and spikes that shoot up from the floor. Part 2 has crawlers and wraiths,
which follow walls too, and burners. Part 3 has worms, which push, and
shooters; and in its other world, devils. None moves at random. All take their
turn in the order of their numbers, once in each half of
[a pass](game-loop.md#a-pass-and-its-two-halves): at `0000:4965` in Part 1's
`paga1.002`, 1.01, and at `0000:4e1c` in Part 2's `paga2.002`. The addresses are
in the part's that has the creature; Part 3's are in `paga3.002`, segment
`0000`.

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
of the next row. Al may therefore cross a spider's path,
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

### Crawlers

Part 2's, at `0000:519b`: a head with a tail, two cells long. A crawler looks
for its way as a [spider](#spiders) does, and starts with:

| Number | Goes | Turns to |
|---|---|---|
| 32 | Up | Right |
| 33 | Down | Right |
| 34 | Left | Up |
| 35 | Right | Up |

What differs from a spider:

- **Its tail shuts the way.** The cell it's in holds 32 once it has arrived, and
  the one before 33, until it has left them behind (`0000:5bd1`). So it never
  turns back, and stops others: Al, boulders, wraiths and other crawlers.
- **Shut in** on all sides it stays, and wriggles (`0000:5eb6`), until a way
  opens. It isn't trapped, and leaves no gem.
- **It kills Al** in its cell or one of the four next to it, looked at when it
  sets off and also when it arrives. One that's shut in kills as well.

### Wraiths

Part 2's, at `0000:519b` and `0000:6658`. A wraith goes as a spider does,
turning back where it must, and starts with:

| Number | Goes | Turns to |
|---|---|---|
| 40 | Up | Right |
| 41 | Down | Right |
| 42 | Left | Up |
| 43 | Right | Up |

- **It kills Al** as a crawler does.
- **It moves levers.** Setting off for a cell, it moves the first lever it finds
  next to that cell: ahead, behind, on its side, on the other. Only one, and
  again whenever it comes by.
- **Its cell** holds 40, and so stops others. In room 20 it doesn't, and wraiths
  go through each other there.
- **More of them** come out of [amulets](al.md#part-2s-amulets) and in
  [room 6](room-events.md#part-2s-levers), each going left at first.

### Burners and levers

Part 2's, at `0000:6241`. Each burner has a lever of the same place in its list:
burner 44 in the floor goes with lever 54 on the ceiling, 45 with 55, and burner
68 in the ceiling with lever 78 on the floor.

- **A lever that's up** has its burner lit. The first five of each kind start
  up, the others down. Burners look at their levers in their own turn, so one
  lights or goes out in the same half.
- **The flame** is one cell high: above a burner in the floor, below one in the
  ceiling. It kills Al there, and stops and harms nothing else.
- **A lever without a burner** may do something [of its
  room's](room-events.md#part-2s-levers).

Once a creature has killed Al, those after it miss their turn in that half.

### Worms

Part 3's. A worm goes as a [crawler](#crawlers) does, with a tail that shuts the
way. The cell it's in holds 43 once it has arrived, and the one before 42. Worms
and devils start alike (`092a`):

| Number | Goes | Turns to |
|---|---|---|
| 41 | Up | Left |
| 42 | Up | Right |
| 43 | Down | Left |
| 44 | Down | Right |
| 45 | Right | Up |
| 46 | Left | Up |
| 47 | Right | Down |
| 48 | Left | Down |

- **It harms nobody.** A worm that arrives where Al is, or beside him while
  going his way, pushes him a cell on, if that holds 0 (`4f48`, `6544`). One
  that's shut in pushes him from any side. He's pushed once in a half at most,
  and can't step back against it in the next.

### Shooters

Part 3's, number 40, at `5ed3`. A shooter stays where it is. It kills Al beside
it, or in its row or column with nothing in between but floor and ooze: he dies
at once. A gem, rubble, a boulder or a statue in between saves him.

### Devils

The [other world's](al.md#the-other-world), in Part 3. A devil goes as a
[spider](#spiders) does, turning back where it must. Its cell holds 40, and so
stops others. Beside Al, looked at as it sets off and as it arrives, it sends
him back to the room he came from, which costs no life.

## In Reluva

Each part's `Rules::creaturesTurn` and what it calls, with
`PartRules::findWay` for those that follow walls. Part 1's leaves out the
[hang](#slips-in-the-original): once a spear has taken Al, no other does. A
spider can't leave the room, as what's outside counts as wall.

## Sources and checks

- **Where the facts come from:** each part's `.002` at the addresses above. The
  spider's part was read twice, once from its instructions.
- **How it was checked:** all 20 rooms as they start, and made-up rooms with
  spiders in corridors, bends, dead ends and the open, trapped ones among
  every number they change, a snake, and spikes at 2, 3 and 8 rows, were run
  in the original and in a model of these rules, and the saved games compared
  ([Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original)).
- **Part 2's** were compared the same way with the engine itself: all 20 rooms
  left alone, and made-up ones with a wraith that works levers, one that kills,
  a crawler shut in, one that kills, flames from above and below
  ([Part 2's TESTING.md](../games/paganitzu2/TESTING.md#against-the-original)).
- **Part 3's** likewise: worms in corridors, bends and shut in, pushing Al from
  each side, shooters beside him and at a distance, through ooze and past each
  thing that's in the way, and devils ([Part 3's
  TESTING.md](../games/paganitzu3/TESTING.md#against-the-original)).

### Slips in the original

All of these are Part 1's.

- **It can hang.** If spikes catch Al from the row right below him, with
  something solid right above him, they catch him again in every half, and
  the game never looks at the keys. Seen in room 19: with the boulder in cell
  157 pushed to 159, Al steps to 175, above the spikes in 191. Nothing solid can
  be brought to that place in rooms 10, 11 and 13 *(inferred)*.
- **A spider in the top or bottom row** isn't kept in the room: the first three
  tests look past its edge, at other variables. One that leaves stops the game
  with an error, seen in made-up rooms. The rooms' walls keep them in, but for
  room 5's pipes, if spiders were trapped against those of its top or bottom row
  *(inferred)*.
- **A test never holds:** one on a spider's way, which can't have the value
  it's compared with (`0000:4c9f`) *(from the code)*.

## Open questions

None.

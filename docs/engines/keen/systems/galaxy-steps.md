# Commander Keen: how episodes 4 and 5 run

> **Status:** done · **Code:** `src/engines/keen/galaxy/world.cpp`, `level.cpp`, `movement.cpp`, `objects.cpp`, `scene.cpp`, `console.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

As in [episodes 1 to 3](vorticons-steps.md), the game goes on in steps, and
things go farther in a longer one. Objects are run differently: each is in a
state, a line of the program's own table that says its pictures, how long it
lasts, how it moves and what comes next.

This page has the clock, the order of a step, objects and their states, how the
map stops them, the picture, random numbers, and how the demos are kept in
time. [Keen](galaxy-keen.md) has a page, and so have the creatures of [episode
4](../games/keen4/systems/creatures.md) and
[5](../games/keen5/systems/creatures.md).

## How it works

Addresses are places in the unpacked program, episode 4's unless a table
says otherwise; those called data are places in its data segment.

| What | Episode 4 | Episode 5 |
|---|---|---|
| The timer's interrupt | `0x18d35` | `0x19cd3` |
| The step function | `0x17760` | `0x186fd` |
| Refreshing the screen | `0x181ae` | `0x1914b` |
| A level | `0x08d96` | `0x08d08` |
| Reading the controls | `0x08b17` | `0x08a93` |
| Running an object | `0x0ae57` | `0x0a17f` |
| Spending ticks on a state | `0x0acae` | `0x09fd6` |
| The view follows Keen | `0x0869d` | `0x08619` |
| The same on the map | `0x08553` | `0x084cf` |
| A random number | `0x1d04a` | `0x1dfe6` |
| Reading a demo | `0x14fbe` | `0x15f5b` |
| The title's screens | `0x03b9b` | `0x03b95` |
| Data: the clock | `0xa53d` | `0x9ba5` |
| Data: a step's ticks | `0xa54c` | `0x9bb4` |
| Data: the first object | `0xa7d6` | `0x9e3e` |

### The clock

- **A tick** is a 70th of a second. The timer's interrupt runs 560.7 times
  a second while there's music, and counts every eighth time; without, it
  runs 140 times and counts every second.
- **A step** ends once at least 2 ticks have gone by since the last. If more
  than 5 have, the step is 5 long and the clock is set back, so the rest is
  lost. The step function is called at the end of the screen's refresh.
- **While a demo is played or recorded, every step is 3 ticks,** whatever
  the computer's speed.

### The order of a step

In a level (`0x08d96`), and on the world map, which is level 0:

1. The controls are read.
2. Each object in the list, Keen first, wakes, sleeps or runs.
3. If Keen stands on something that moves, it carries them (`0x0cecd`).
4. Each pair of awake objects is tried, in the list's order. When their
   boxes overlap, the first one's state's contact function is called, then
   the second's.
5. What Keen touches in the map's tiles is dealt with (`0x0d0e9`; on the
   map, `0x0e199`).
6. An object that reached the map's last row is removed, or loses Keen a
   life if it's them. Each one that moved or changed its picture is given
   to the screen by its state's drawing function.
7. The view follows Keen, as on the map in episode 4's level 17 too.
8. The score box is redrawn (`0x0da3f`).
9. The screen is refreshed, and the step function waits.
10. The keys are seen to: status, menus and cheats (`0x078a5`). A demo is
    left when a key is pressed, or when it runs out.

The level ends when the game is told to leave it (data `0x7a70`; `0x6f70`
in episode 5).

### Objects

A list, each object 76 bytes. Places are in 256ths of a tile.

| Bytes | What |
|---|---|
| 0–1 | Kind; 2 is Keen |
| 2–3 | 0 asleep, 1 awake, 2 always awake, 3 removed when far from the view |
| 4–5 | 1 when it has to be drawn again |
| 6–7 | How [the map stops it](#clipping): 0 not at all, 1 by its picture's box, 2 by a box of its kind |
| 8–9 | How many calls of its think function to leave out |
| 10–13 | Place across and down |
| 14–17 | Which way it faces, across and down: −1, 0 or 1 |
| 18–21 | How far it went in this step |
| 22–25 | Speed across and down |
| 26–27 | Ticks spent in its state |
| 28–29 | State |
| 30–31 | Picture |
| 34–41 | Its box: left, top, right, bottom |
| 42–43 | Its middle, across |
| 44–53 | The same in tiles |
| 54–55 | The ground it's on, 0 for none; 25 on something that carries it |
| 56–61 | What stops it on its left, above it and on its right |
| 62–69 | Its functions' own |
| 70–71 | Its sprite on the screen |
| 72–75 | The next object, and the one before |

- **Waking:** an object asleep wakes when its box is within a tile of the
  view, 21 tiles by 14.
- **Sleeping:** one awake (1) and more than 4 tiles outside the view, or 6 in
  episode 5, sleeps only when a random number is under twice the step's ticks,
  so most stay awake for a while. One of 3 is removed at once.

### States

A state is 30 bytes in the program's data.

| Bytes | What |
|---|---|
| 0–3 | Pictures facing left and right; with no right one, the picture stays as it was |
| 4–5 | How it runs, in the next table |
| 6–7 | Whether a long step may pass over it |
| 8–9 | Whether it's pressed to the ground |
| 10–11 | How many ticks it lasts; 0 is for ever |
| 12–15 | How far it goes, across and down, the way it faces |
| 16–19 | Think function |
| 20–23 | Contact function |
| 24–27 | Drawing function |
| 28–29 | The state after it |

| How it runs | Moves | Thinks |
|---|---|---|
| 0 | Once, as it ends | As it ends |
| 1 | By its distance for each tick | As it ends |
| 2 | Not by itself | At each step; it doesn't end by itself |
| 3 | Once, as it ends | At each step, and as it ends |
| 4 | By its distance for each tick | At each step, and as it ends |

A step's ticks are spent on the state until it ends, and what's left goes to
the next one. That one is given one tick less than it lasts if it would end
too, unless it may be passed over, so its picture is seen. A think function
may set another state, which starts at 0 ticks.

The moves of the whole step are then added up and cut to 239 either way,
under a tile. An object pressed to the ground is moved down by 16 more than
it goes across, so it follows a slope, and the map stops it there.

### Clipping

The front layer's first four lists say what stops an object from the top,
right, bottom and left of a tile ([the tiles'
table](../formats/galaxy-program.md#the-tiles-table)). A number of 0 is
nothing. For a top or a bottom the lowest three bits are the slope: how far
below the tile's top it is at each side, in 256ths of a tile.

| Bits | At the left | At the right |
|---|---|---|
| 0 | 256 | 256 |
| 1 | 0 | 0 |
| 2 | 0 | 128 |
| 3 | 128 | 256 |
| 4 | 0 | 256 |
| 5 | 128 | 0 |
| 6 | 256 | 128 |
| 7 | 256 | 0 |

- **On a slope** the object's middle is what counts. Keen alone is kept on one,
  or under one, where it ends.
- **Without a state** an object is pressed to the ground: the program takes the
  first bytes of its data for one.
- **Pressed to the ground** and gone over an edge, an object stays at its
  height, so that its function can turn it back.
- **By a box of its kind** an object is tried across first, then down, and is
  put back where it was if a tile's in the way.
- **Falling** adds 4 to a speed at every other tick, those with an odd clock,
  up to 70; what falls slowly gets 3. At the top of a rise the rest of the step
  is lost (`0x0b085`).

### The picture

- **The view** is 20 tiles by 12.5, and scrolls by 2 pixels across and 1 down.
  How far it has to go is counted in signed words, so from 128 tiles or more
  away it sets off the wrong way. It keeps Keen between 9 and 12 tiles from the
  left, and on the ground 140 pixels from the top. It never shows the map's
  outer two tiles.
- **Tiles that move** are changed all over the view when their time is up, each
  by what the two tables have. Out of view they stand still.
- **Sprites** are in four layers, drawn one after another. Before the last, the
  front tiles with the top bit of their sixth number are drawn again, so Keen
  can go behind them. Sprites of 4 or 2 shifts are seen only at each second or
  fourth pixel.
- **The score box** is a sprite at 4 pixels from the corner, and a demo has
  "DEMO" in its place.
- **Fading** takes four palettes, 6 of the monitor's pictures each.

### Random numbers

A table of 256 bytes, the same as [episodes 1 to
3's](vorticons-steps.md#random-numbers), and its place goes on by one before
each reading. Each level starts it again (`0x1d022`): at 0 for a demo, and
otherwise at the hundredths of a second of the computer's clock. There's no
other maker.

### Demos

A [demo](../formats/galaxy-graphics.md#demos) is what the controls were at
each step. As every step in it is 3 ticks and its random numbers start at 0,
it always goes the same way.

- **Playing one:** the title goes round its screens and demos 0 to 3, each in
  turn. The fifth recording goes with the high scores.
- **It ends** when the recording does, or Keen leaves the level.
- **Recording one:** [D with F10](galaxy-windows.md#the-keys-for-testing) asks
  for a level, 0 to 21, and starts it with what Keen has (`0x064a0`). The same
  keys end it, and the level counts as done; they ask for the number its file,
  `DEMO` and that number, is to have, 0 to 9 (`0x06534`). There's room for
  2,047 changes of what's held (`0x15339`), and the original stops with an
  error after them.

### Controls

The keys, a joystick or a demo give a direction across and one down (−1, 0
or 1), and two buttons, jump and pogo. Shooting is a key of its own, the
space bar at first.

In a demo, and when the player chose to shoot with the two buttons, both at
once shoot instead. The pogo button alone then counts only once it's been
down for more than 8 ticks, or is let go before that, so that a shot begun
with it isn't taken for a bounce.

## In Reluva

Both episodes play by it.

- **States** are read from the player's program. Their functions are written
  here, and found by the addresses in a state's line; one that isn't known
  does nothing.
- **The picture** is drawn whole at each step, where the original draws what
  changed.
- `reluva-tool keen check` tells each demo's level and length in steps, and
  `reluva-tool keen record` plays a list of keys and writes down each step. The
  harness that does so with an original is in
[tools/keen-re/](../../../../tools/keen-re/README.md).

## Sources and checks

- **Where the facts come from:** the two programs, at the addresses given.
- **The demos' lengths and bits:** demo 0 of each episode, played by the
  original, had at each step the controls its recording gives: 812 steps in
  episode 4 and 842 in 5. Demos 1 to 3 went on for as many steps as their
  lengths add up to.
- **Left alone against stepped:** each program, unchanged, played demo 0
  while its memory was sampled. Keen went through every state of the stepped
  one's record, in order: 692 in episode 4 and 801 in 5. It took 35.8 and
  37.1 seconds, against 34.8 and 36.1 for that many steps of 3 ticks, and the
  screen fading.
- **The states:** in the records of the demos, and of three runs besides,
  the rule gave the state and the ticks spent in it for 50,828 of 51,048
  steps of an object. In 202 of the others a function had set another state,
  and in 18, two creatures' in episode 4, the ticks alone.
- **Reluva's steps against the originals':** the same in all that
  [Keen's page](galaxy-keen.md#sources-and-checks) lists.
- **The same demo twice** gave the same record, for the title's four in
  each episode.

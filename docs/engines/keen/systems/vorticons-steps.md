# Commander Keen: how episodes 1 to 3 run

> **Status:** partial · **Code:** `src/engines/keen/vorticons/world.cpp`, `movement.cpp`, `random.cpp`, `console.cpp` · **Checked against:** the original running · **Confidence:** from the code unless marked

## Overview

The game goes on in steps, about 24 a second. In each, it reads the keys,
moves every object, sees which touch and draws the screen. How far things
go in a step depends on how much time went by since the last one, so a slow
computer skips ahead instead of slowing down.

This page is what every object rests on: the clock, the order of a step,
the objects' memory, falling, walls and random numbers. What they do is told
for episode 1 alone so far: [Keen](vorticons-keen.md), [the
tiles](vorticons-tiles.md), [the creatures](vorticons-creatures.md) and [the
map](vorticons-map.md).

## How it works

Addresses are places in the unpacked program, episode 1's unless a table
says otherwise; those called data are places in its data segment.

| What | Episode 1 | Episode 2 | Episode 3 |
|---|---|---|---|
| The timer's interrupt | `0xbf97` | `0xb6af` | `0xca0d` |
| The step function | `0x0239` | `0x0239` | `0x0239` |
| A level | `0x4b69` | `0x78cd` | `0x8172` |
| Reading the controls | `0x5a39` | `0x200c` | `0x1fa1` |
| An object too far from the view | `0x3296` | `0x60d8` | `0x6934` |
| Whether two objects touch | `0x29bd` | `0x57ff` | `0x6049` |
| Falling | `0x2c2a` | `0x5a6c` | `0x62b4` |
| The table's random number | `0xc0ce` | `0xb7e6` | `0xcb44` |
| The adding random number | `0xc05c` | `0xb774` | `0xcad2` |
| Data: the clock | `0x5135` | `0x5111` | `0x5361` |
| Data: a step's ticks | `0x5b14` | `0x5af0` | `0x5d40` |
| Data: the objects | `0x6eda` | `0x6eb6` | `0x7106` |

### The clock

- **A tick** is one run of the timer's interrupt, 145.65 a second (the
  timer's 1,193,182 divided by 8,192). Each adds 1 to a 32-bit clock, and
  every eighth calls the computer's own interrupt.
- **A step** begins once at least 6 ticks have gone by since the last one
  began. Its length in ticks is kept for the rest of the step, and is never
  more than 15: time over that is lost. A fast computer therefore makes
  about 24 steps a second, all of 6 ticks *(confirmed)*.
- **A level's first step is 15 ticks long,** because the clock starts at 0
  before the screen fades in *(confirmed)*.
- **Time spent in a window** opened by a function key isn't counted: the
  last step is taken to begin when the window closes.

### The order of a step

In a level (`0x4b69`):

1. The step function waits, and counts the ticks.
2. The controls are read.
3. Each object in the table, from the first (Keen), thinks and moves. It's
   copied to a place of its own (data `0x8220`) and back, so an object sees
   the ones before it already moved, and the ones after it not yet.
4. The view follows Keen (`0x3418`).
5. Each pair of objects is tried, in the table's order. When they touch, the
   first one's touch function is called, then the second's.
6. The objects are drawn, from the last to the first, so Keen is on top.
7. What Keen touches in the map's tiles is dealt with (`0x42ea`).
8. The doors, platforms and moving tiles go on (data `0x7fd6`, 36 bytes
   each, with their function at 34).
9. The screen is shown (`0x0289`).
10. The status and cheat keys (`0x11f0`), then the function keys (`0x0c51`),
    are seen to.

The level ends when the game is told to leave it (data `0x6c60`), or when
Keen's kind is 0. On the world map (`0x7c04`) the same step function is
used, with Keen alone.

#### A level's start

Keen stands, facing right, without speed. The rest of his record and the
buttons of the last step stay as the level before left them: so a button held
since then isn't pressed anew, and
[a picture](vorticons-keen.md#the-pogo-stick) can be from there.

### Objects

A table of 54 bytes each. Places and speeds are in 4,096ths of a tile.

| Bytes | What |
|---|---|
| 0–1 | Kind; 0 is a free place, 1 is Keen |
| 2–3 | 1 when awake |
| 4–11 | Place across and down, 32 bits each |
| 12–27 | Its box on the map: left, top, right, bottom |
| 28–31 | How far it goes in this step, across and down |
| 32–35 | Speed across and down, for a tick |
| 36–39 | Its think function's own |
| 40–41 | Picture |
| 42–43 | Time, for its think function |
| 44–49 | Its think function's own |
| 50–51 | Think function, called at each step |
| 52–53 | Touch function |

- **Waking:** an object wakes when its place is within the tiles from 1
  before the view's top left one to 22 right and 11 below it, and thinks in
  the same step.
- **Sleeping:** one more than 8 tiles left of or above that tile, 28 right
  or 18 below, sleeps if its kind is under 9 (14 in episode 3), and is
  removed otherwise. Keen never sleeps, nor do kind 7 in episode 2 and
  kind 10 in episode 3.
- **Leaving the map** removes an object of any kind but at the top, where
  it's put back at 0.
- **Touching:** two boxes touch when they overlap or share an edge. An
  object whose box has its left at 0 touches nothing.
- **Pictures** that move go by the clock (its bits above the fourth or
  fifth), not by an object's own time, so all of a kind keep step.

### Moving and falling

For each tick of the step, falling (`0x2c2a`) adds 3 to the speed down and
keeps it from −400 to 200; after every tick but the last, the speed is added
to the step's move. Speeding up along the ground (`0x2b9a`) does the same
with its own amount, up to 120 either way.

Then (`0x2c6d`) the speed the step ended with, times its ticks, is added
too. So a falling object goes about twice as far as its speed says
*(confirmed)*. The move is cut to 3,840 either way, 15/16 of a tile.

Walls then stop it (`0x2c97`), first down or up, then to the side
*(confirmed)*:

- They're only looked for where the edge of the box that leads comes into
  another tile, along the tiles that the edge now touches, from the top or the
  left.
- A tile stops an edge by the [table's number](../formats/vorticons-program.md#the-tiles-table)
  for the side that meets it: a box falls on a tile's top.
- At the first that does, the box is put against it, and its speed that way
  is 0. So a box already inside a wall goes on through it.

### Random numbers

There are two makers, both started once, as the program starts.

- **A table** of 256 bytes (data `0x5159`), the same in all five episodes.
  Its place goes on by one, from 255 to 0, before each reading. It starts at
  the hundredths of a second of the computer's clock (`0xc0ac`).
- **An adding one** (`0xc05c`), given the largest number wanted. It keeps
  17 numbers of 16 bits, their running sum and two places among them (data
  `0x5259`). A draw adds the two places' numbers and 1, puts the result in
  the first place, adds it to the sum, and moves both places back by one,
  from the first to the last. The answer is the sum's low bits, as many as
  the largest number wanted has, halved if that's over it: so small numbers
  come up more often. It starts from 17 numbers in the program, the fifth and
  the last replaced by the time of day, and one draw (`0xc013`).

### Controls

The keys, the mouse or a joystick give a direction (0 to 7, clockwise from
up, or 8 for none) and two buttons, jump and pogo; both together shoot
*(confirmed)*. The keyboard's interrupt (`0xbe1a`) keeps a byte for each
key, so a key counts for as long as it's down.

The program can also record these to a file, `DEMO` and a number, a byte to
a step (bit 0 jump, bit 1 pogo, bits 2 to 5 the direction), and play them
back (`0x5b3d` to `0x5bc9`). Nothing in it calls that.

## In Reluva

Episode 1 runs so. Its steps are those of a fast computer: 6 ticks, and more
only where Reluva's own computer can't keep up.

- **The time of day** that random numbers start from is the computer's.
- **DEMO files** aren't read.
- **The harness** that steps an original is in
  [tools/keen-re/](../../../../tools/keen-re/README.md); `reluva-tool keen record`
  writes the same record from Reluva.

## Sources and checks

- **Where the facts come from:** the three programs, at the addresses given.
- **Left alone against stepped:** each program, unchanged but for where its
  random numbers start, stood in its first level while its memory was
  sampled several hundred times a second. The stepped one, given a step of 15
  ticks and then steps of 6, went through the same states in the same
  order, every object's place and picture and the table's place among them:
  250 states in episode 1, 302 in 2 and 254 in 3, none missing.
- **The rule for falling** gave the move and speed of 629 of the 692
  recorded steps in which an object's speed down grew. In 33 of the others it
  ended at a stop; in 25 Keen was [rising on the pogo
  stick](vorticons-keen.md#the-pogo-stick), which slows by 2 a tick; the last 5 weren't looked into.
- **The adding random numbers** were followed through 40 changes of their
  memory, each reached by the rule.
- **The same keys twice** gave the same record in each episode: on the
  map, in the first level, and in 450 steps of keys chosen at random in the
  second.
- **Episode 1 in Reluva** gives the original's record for the same keys
  ([how that was tried](vorticons-keen.md#sources-and-checks)), which all of the
  above but the function keys' windows is part of.

## Open questions

- What each object's own values are for in episodes 2 and 3: phase 5 finds
  them, object by object.

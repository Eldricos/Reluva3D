# Test Drive: drawing the road

> **Status:** done · **Code:** `src/engines/testdrive/game/{canvas,road_sight,road_picture,driving_screen,moment,player_driver}.cpp` · **Checked against:** the original's drawing run alone, picture by picture · **Confidence:** confirmed unless marked

## Overview

The view through the windscreen: a road that bends, climbs and dips between
a cliff on its right and a drop on its left, with signs, traffic and the
police on it, and the road behind in the mirror. What's round it, the car
from inside, is in [dashboard.md](dashboard.md).

## How it works

### The loop

The drawing goes round as fast as the computer can (`0x1e22`), beside the
timer that drives the car ([driving.md](driving.md#the-clock)). Each time:

1. it copies the driving's state (`0x2013`), so that a step in between
   doesn't show;
2. it looks along the road ahead (`0x2054`), and behind (`0x2478`);
3. in a picture of its own, 320×112, it draws the sky and the ground
   (`0x2edc`), what's on and beside the road (`0x28c5`), and the same for
   the mirror (`0x33fb`, `0x2f7a`);
4. over that come the mirror's frame, the ticket, and what's said at the
   road's end (`0x349d`);
5. rows 19 to 110 go to the screen (`0x3af7`): the rows above are the car's
   roof;
6. the instruments (`0x35c6`) and the gear lever (`0x351a`) are drawn on
   the screen itself.

The picture has three of the screen's four planes. The fourth is filled
once, at the stage's start (`0x1df0`), so the view has colours 8 to 15: a
black that's 8, and the bright ones.

A step that ends the drive comes in the middle of a picture, and the loop
stops there (`0x1e69`). So after a wreck, or on leaving, the instruments are
up to date and the view is as it was.

### Where the road is

Ahead, up to 39 stretches are looked at from the car's own on, and behind
up to 24, from two stretches back. For each (`0x2054`):

- **The slope** adds up: 4 times each stretch's
  ([tdega-exe.md](../formats/tdega-exe.md#the-roads)), in 1/256ths of a
  degree. A stretch is 15 units long, so it goes up by 15 times the sine.
- **The angle** starts with where the car points
  ([driving.md](driving.md#numbers)) and adds up in the same way, by 64
  times each stretch's curve, 75 degrees at most. It takes the road
  sideways by twice 15 times its sine.
- The driver's eyes are 12 units over the road, and an eighth of the car's
  place across the road is how far they are from its middle.
- The first stretch is 49 units away, and each is 15 more.

On the screen:

| | Ahead | In the mirror |
|---|---|---|
| Level with the eyes | Row 70 | Row 10 of its 17 |
| Straight on | Column 120 | Column 280 |
| As far to the side as it's away | 150 pixels off, 800 at most | 37½, 200 at most |
| Half the road's width, at a distance of *d* | 10,125 / *d* pixels | Half of that |

A row is worked out by sines (`0x2421`): 180 pixels times the height, over
the longer of the distance and the way to the side, times the sine of the
angle whose tangent is the longer over the shorter. It's at most 69 rows
from the level one, and in the mirror a quarter of that. The shoulders are a quarter of half the road's width more on
each side.

The edges between two stretches are followed row by row (`0x3a37`), from
the horizon down. Only what's changed since the last picture is worked out
again: the rows down to the last stretch that's as it was are kept.

### What hides what

- **The cliff** is on the right, from the road's edge up. Where the road
  bends behind it, everything further on is hidden, and the road ends there
  (`0x2254`). Behind, it's the same in the mirror.
- **A hill** hides what's behind it: things further on are cut at the
  highest row of the road before them.
- **The drop** is on the left: sky down to the road. Inside a bend to the
  left that goes out over it, there's ground instead (`0x2df1`).

The sky's colour is 4, the cliff's and the ground's 2, the shoulders' 1 and
the road's 0: a plane each, and 8 more for the fourth.

### What's on the road and beside it

The stretches are gone through from the nearest (`0x28c5`), and what stands
or drives on each is kept in a list, to be drawn from the furthest to the
nearest. How large it is goes by the road's width there: signs, poles and
marks have four sizes, and cars five.

| What | Where |
|---|---|
| The line in the middle | A dot on each stretch, four stretches on and four off |
| Poles | At the left edge, on every 16th stretch |
| Marks on the cliff | On the nearest 15 stretches: 16 pairs of bytes over and over, a kind and how far up it is (`DS:0x203e`). The kinds are two of rock, one of weeds and three of crack; a kind of 6 or more is none. They're drawn by XOR |
| Signs | A stretch's object, 2 to 8 (`0x2a54`): a bend to the right, one to the left, a winding road, limits of 30, 55 and 65, and a gas station in a mile. On the right, or with the top bit set, on the left. Each has a post, `pst` |
| Cars | In the middle of their lane. When the whole road is in sight, the nearest one past it in each lane is drawn at its end, at the smallest size (`0x2d00`) |
| The police | Its lights are on for 8 steps, and off for 8. Its size changes only once it's more than a stretch from where it last did, unless it's passing us (`0x2b9e`) |
| Oil, potholes, gravel, rocks | At one of four places across our lane (`0x2c57`) |

The line, the poles and the marks go by a count of the stretches passed
since the program started, so where they are depends on what was driven
before.

In the mirror there are the line, the poles, the signs from behind, the
cars and the police. A car that came towards us is seen from behind there,
and one going our way from the front (`0x2f7a`).

### What's said

- **A ticket** is drawn over the view as the police car leaves
  (`0x34ae`).
- **At the road's end** a line of text is on row 80, in the middle: one for
  the gas station, and one for the dealership at the last stage's
  (`DS:0x1ff7`, `DS:0x2019`).

### After a wreck

The windscreen breaks in seven moments (`0x392c`), as fast as they're
drawn. For the first the view is drawn again; each adds its lines
(`0x3986`): how many at `DS:0x2532`, their ends at `DS:0x2539`. The first
moment's go out from one point. Then the game waits for a key other than a
direction (`0x1f7b`) and puts another car where the last one was; or if
that was the last, it shows *Game Over*, and waits then (`0x1eda`).

### The dealership

When the last stage's car has stopped, the dealership is drawn in place of
the view, with the mirror's frame over it; after a key a note, and after
another the drive is over (`0x38eb`).

### The original's own mistakes

- **What's cut by the left edge** of the view, or of the mirror, is drawn
  wrongly (`0x5d95`): the right edge no longer cuts it, it's gone while
  there are still 7 pixels of it, and when it's 1 to 3 pixels past a byte's
  start, its first 8 pixels are mixed with those that are hidden
  (`0x4f25`, `0x8442`).
- **Straight to the side.** From 128 times as far to the side as away, or
  the other way round, an angle is taken for 68 degrees, though it's all but
  90 (`0x3a18`).
- **The ground inside a bend** starts at a row that's doubled each time the
  view is drawn (`0x2df1`). It's worked out afresh for every picture but a
  wreck's.
- **A car in the obstacle's place.** When a car is forgotten, the list may
  be moved one place too far ([driving.md](driving.md#the-originals-own-mistakes)),
  and a car drawn as an oil patch or the like would be. No drive came to it.

## In Reluva

| Class | What it does |
|---|---|
| `Canvas` | Shapes, lines and letters on a picture of 16 colours, with the left edge's mistake |
| `RoadSight` | Where the road is, ahead or behind |
| `RoadPicture` | The view and the mirror |
| `DrivingScreen` | The whole screen: the view, the [dashboard](dashboard.md), the cracks, *Game Over* and the dealership |
| `momentBetween` | How a drive looks between two steps, for *Smooth Driving* |
| `PlayerDriver` | A stage, with the clock, the keys and the waits |

What it draws is the original's, pixel for pixel, with these differences
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)):

- It draws once a step, 12.5 times a second, as there's nothing new to draw
  between two, but for [Smooth Driving](#smooth-driving).
- The windscreen's seven moments take a step each.
- An obstacle whose place a car has taken isn't drawn.

The tables of sines are worked out; the marks, the cracks and the texts are
read from the player's program. `reluva-tool testdrive drive-picture` writes
the screen at a line of a script.

### Smooth Driving

An option of Reluva's own, off to begin with. The original's road moves by
whole stretches, 12.5 times a second at the most. With this it's drawn at
each of the timer's 100 ticks a second, as often as the computer's screen can
show it. Only the drawing changes: the driving has the same steps, and with
the same keys it's the same drive.

- **What's shown** goes from the last step but one to the last, and gets
  there as the next is due. So it's up to 70 ms behind the driving. The
  sounds and the instruments aren't.
- **The road** is nearer by the part of a stretch that the car has gone
  through, and that stretch's slope and curve go out of the sums bit by bit.
  At its end the view is the one the original has for the next.
- **Where the car points and is across the road** the original works out as
  it gets to a stretch. Here it goes there evenly.
- **The cars** are where they are between two stretches. One that's passed is
  put six stretches behind us at once, and here goes there within the step.
  What comes towards us counts its way through a stretch the other way
  round, which the original's drawing doesn't mind, so there they're up to a
  stretch off.
- **Sizes** are the original's few, so a car or a sign still grows at once.
- The original's mistakes in following the road's edges, and the fractions
  that its tables leave out, aren't there: they'd flicker.

## Sources and checks

- **Where the facts come from:** the program, `0x1dc0` to `0x3b1e`, and the
  library it draws with, from `0x493d`.
- **How it was checked:** the original's drawing and Reluva's were given the
  same drives, and the whole screen compared after every step
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-pictures-compared)).

- **Smooth Driving** has no original to compare with. The view was put beside
  the exact one, and 20 drives over the five stages (523,512 pictures) were
  searched for pictures that change by more than twice as much as those
  round them. What's left of those are mostly cars changing size.

## Open questions

- How many pictures a second the original drew on a computer of its time,
  and so how long the windscreen took to break.
- What the objects are for which nothing is drawn
  ([tdega-exe.md](../formats/tdega-exe.md#what-stands-or-drives-there)).

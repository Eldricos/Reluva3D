# Game++: the ground and the sky

> **Status:** partial · **Code:** `src/engines/gamepp/world/landscapes.cpp`, `src/engines/gamepp/commands/landscape.cpp` · **Checked against:** the hosted game's first tutorial · **Confidence:** confirmed unless marked

## Overview

A mission's scripts put up its land, a model with maps beside it
([maps.md](../formats/maps.md)), and a sky of one or more domes over it.

## How it works

### The land's height

The scripts ask the height map (`0x32a`) for the ground under a place.
It's worked out between the four points around it (0x6a8260):

- The points are spread evenly from the map's least *x* and *z* to its
  greatest: a point is (count − 1) / (greatest − least) of the way.
- Past an edge the ground is folded back, as in a mirror.
- A point of height 0 is a hole, and takes the height of the point beside
  it.

`0x5` and `0x7` put the height in a Vector's *y*; `0x7` is for what has to
agree between players' games, and doesn't fold (0x6a84b0). `0xa` gives the
map's edges.

### The land's model

`0x1c4`/`0x0` shows the land's model on a stage. Its value is one word,
whose member 1 is an instance like any other.

The land is dark where the player hasn't been (0x68db40). On each frame
the program takes the cells of what's known
([units.md](units.md)), 255 for one that's seen or sensed now, 127 for
one that has been, 0 for the rest, and smooths them: with the two beside
it a cell counts twice and they once, and so again with the rows before
and after, all in whole numbers and with 0 past the edges. Each corner of
the model takes the cell it's in, or the nearest. Half of that, out of
127, is its colour instead of its material's, for all the light there is.

`0x348`/`0x1e` gives the kind of ground at a place, as the passability map
has it.

### The sky

A Sky (`0x1bc`) is 25 words. Five numbers are kept as set, now, and
before, so that a picture between two steps can be between them:

| Words | Number |
|---|---|
| 0–2, 3–5 | How far its picture has moved, along *x* and *z* |
| 6–8 | Its haze |
| 9–11, 12–14 | Its colours low down and overhead |
| 15 | Its stage |

It is a dome, of which only a third is made: from 60° left of the way the
camera looks to 60° right, with the camera in its middle but always at
the same height (0x5f0b20, 0x5f0ee0). It has as many rings as the script
says. The first one's radius is the whole radius *R* over 2(*n* − 1)^1.4,
and each next one is as many times larger as it takes for the last but
one to reach *R*, which the last is. A ring of radius *r* is at

*y* = (1 − *r*²/*R*²) · 4*h*/3 − *h*/3

so the dome starts below the ground. Its picture lies flat over the
world, repeated so many times over *R*. The colour of a corner goes from
low to overhead by *t*^64, where *t* is 1 − *r*²/*R*² (0x5f1260).

A corner also has a haze, by the Sky's number *(guessed)*. It has no
effect in Direct3D, which works out a corner's fog itself.

### Fog

The scripts give a stage a colour and a thickness of fog (`0x3ac`/`0x50030`),
in hundredths (0x66a3b0); `0x5002f` takes it away. It's Direct3D's fog by
the corner: none up to so much short of the stage's furthest depth, then
evenly more, and only fog at the furthest. With a thickness of 10 and a
furthest depth of 933.3 it starts at 840. It goes by how far a corner is
from the camera, not only ahead. What's past the furthest depth is cut off.

The colour keeps the top four bits of each channel, for both halves of
the byte (0x77f830). For what's added it's black (0x77e3bc), so that fades
out. The background (`0x50019`), behind the sky, has the colour in full.

### Pictures that are added

What a picture's name starts with says how it's laid over what's behind:
one whose name starts with `ad_` is added to it (0x724f8c). Most skies
are.

## In Reluva

- `landscapes.cpp`: reads each map once, and answers for a place.
- `commands/landscape.cpp`: the commands. A dome is a shape of the scene
  ([scene.md](scene.md)), made again for each picture.
- `known_land.cpp`: how light each cell of the land is.
- `scene.cpp` puts a stage's background behind the rest, gives each corner
  its fog and cuts off what's too far.

## Sources and checks

- **Where the facts come from:** the program's code at the addresses
  given.
- **How it was checked:** the first tutorial's opening picture beside the
  hosted game's. Over a strip of sky, the average red of a row is 8 to
  12 of 255 more, from the top down to the horizon; the hosted game's is
  rounded down to 32 levels. The hills are in the same place. Some time
  later, where the land is darkest in the picture its average is
  59, 55 and 34, and the hosted game's 57, 54 and 33. What the hosted
  program gives Direct3D for its fog was logged: linear, by the corner and
  by distance, 840 to 933.3, and 27,000 to 30,000 for the sky.
  `gamepp.unit.landscape`, `gamepp.unit.maps`, `gamepp.unit.scene` and
  `gamepp.unit.radar` keep to it.
- **Confidence:** as marked.

## Open questions

- An instance's own fog (`0x21f`/`0x14003c`), which only the land beyond
  some maps has.
- How the program picks the triangles of a model far off: the hills beyond
  the map have fewer than in Reluva.

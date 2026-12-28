# The Crystal Key: scenes

> **Status:** decoded · **Code:** `src/engines/ishell/formats/scene.cpp` · **Checked on:** version 1.1's five scenes · **Confidence:** confirmed unless marked

## Overview

A `.scene` file is one world: a QuickTime VR 2 movie whose nodes are the
places the player can stand in or look closely at. The file format is
QuickTime's ([quicktime.md](../../../../../common/video/quicktime.md));
this page is what the scenes add to it.

| Scene | World | Nodes | Begins at |
|---|---|---|---|
| `102_Out/world1.scene` | the meadow and the gate house | 65 | 287 |
| `102_Plat/platnew.scene` | the mining platform | 98 | 127 |
| `102_Jung/jung.scene` | the jungle | 25 | 127 |
| `102_City/city.scene` | the city | 28 | 170 |
| `102_Ship/ship2.scene` | the ship | 57 | 229 |

## Layout

Numbers are big-endian; angles are 32-bit floats, in degrees.

### Tracks

| Type | Samples | Holds |
|---|---|---|
| `qtvr` | one a node | the node and its hot spots; its size is the view's, 576 x 324 |
| `pano` | one a node that is all around | its angles, and which picture is its |
| `obje` | one a node that is a still picture | which picture is its |
| `vide` | one a picture | JPEG pictures, or hot spots in Apple's Graphics codec |

A node is a stretch of the movie's time. Its sample in every other track
is the one at the same time, by the tracks' edits. A `pano` or `obje`
track has a list of its picture tracks (reference `imgt`) and of their
hot spots' (`hott`); a node names one of each by its place in the list,
from 1.

### Atoms

A `qtvr`, `pano` or `obje` sample is an atom container: 12 bytes, then an
atom `sean` that holds the others. An atom is:

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its size, with this header and all it holds |
| 4 | 4 | Its type |
| 8 | 4 | Its number among its type |
| 12 | 2 | 0 |
| 14 | 2 | How many atoms are in it; 0 for data |
| 16 | 4 | 0 |
| 20 | | The atoms, or the data |

The `qtvr` track's description holds a container too, 16 bytes in: the
scene's own. Its `vrsc` has the first node's number at 8.

### A node (`qtvr`)

- `ndhd`: at 4 its kind, `pano` (all around) or `obje` (a still picture);
  at 8 its number.
- `hspa`: an atom `hots` for each hot spot, whose number is the hot
  spot's, 1 to 255. In it:
  - `vrsg`: its name, a 16-bit length at 2 and the text at 4. The game
    writes the node it leads to, or `?` where a script decides.
  - `hsin`: its kind at 4, `link` or `undf`.
  - `link`, of a link: the node it leads to at 4; at 32 which angles to
    have there (1 pan, 2 tilt, 4 field of view), and those at 36, 40 and
    44 *(published)*. None of the game's sets any.

### A view all around (`pano`)

`pdat`:

| Offset | What it is |
|---|---|
| 4, 8 | The picture's track and the hot spots', by the lists, 32 bits each |
| 12, 16 | Least and most pan, 0 and 360 |
| 20, 24 | Least and most tilt, -44 and 44 or -49.8 and 49.8 |
| 28, 32 | Least and most field of view, from top to bottom |
| 36, 40, 44 | The pan, tilt and field of view to begin with |

The picture is the inside of a cylinder, stored on its side: a row is a
column of the view, the view's top on the left, and the rows go around
from the bottom up. Pan grows to the left. The pictures are 768 x 2496,
792 x 2112 or 796 x 2112.

The hot spots' picture is as large, and each pixel is the number of the
hot spot there, 0 for none.

### A still picture (`obje`)

`imtr` and `hstr` name the picture's track and the hot spots': 4 bytes of
the reference's type, a 16-bit count, and the place in the list. The game
has only objects of one view, which is the picture.

## In Reluva

`Scene` (`src/engines/ishell/formats/scene.h`) reads the nodes, and a
node's pictures as they're asked for. `reluva-tool ishell scene <file>`
lists a scene's nodes and reads every picture; with a node, three angles
and a file it draws a view.

## Sources and checks

- **Where the facts come from:** Apple's *QuickTime File Format* names the
  atoms and their fields; which are used, and how, is from the files.
- **How it was checked:** every node of the five scenes was read, with its
  pictures. The views at the angles the [move tables](moves.md) give were
  put beside the first pictures of the moves' films, and match in place,
  angle and size.
- **Tests:** `ishell.unit.panorama`.

## Open questions

None.

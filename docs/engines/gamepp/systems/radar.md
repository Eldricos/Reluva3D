# Game++: the radar

> **Status:** done · **Code:** `src/engines/gamepp/world/radar.cpp`, `src/engines/gamepp/commands/radar.cpp` · **Checked against:** Force Commander 1.0 (US) hosted, its first tutorial · **Confidence:** from the code

The round-cornered window at the panel's left: the landscape from above,
dark where the player hasn't been, with the units on it and, in yellow,
the part of the land that the camera sees. Who knows what of the land is in
[units.md](units.md).

## Overview

The scripts set it up through the Spatial List (`0x3b1`), whose area it
covers, and it draws itself on a stage without perspective:

| Command | What it does |
| ------- | ------------ |
| `0xc` | Starts it (0x69edf0): the colour of selected units, the window's rectangle, the whole picture's, how many of the land's units go to one of the stage's across and down, a dot's size, and the stage |
| `0x12` | Adds a unit's dot (0x6a29b0) |
| `0x1e`, `0x1f` | Puts the dots in their places (0x6a4500), around a centre, at a depth; the second also with a scale |
| `0x23`, `0x24` | The point of the window where a place is, and the place at a point (0x6a5790, 0x6a5980) |
| `0x25` | What part of the land's picture is shown (0x6a5b30) |
| `0xaa`, `0xaf` | The land's picture, and its rectangle |
| `0xb4`, `0xbe`, `0xc8` | Whether the land, what's unknown of it and the camera's view are shown |
| `0xd2` | The stage whose camera it is, and the view's picture |

## How it works

### Places

At a scale of 1 all of the land is shown, and at 0.5 half of it. What's
shown is moved to stay over the land, so the centre isn't always in the
middle. *z* goes up the window. A point is cut to whole units of the
stage, and is counted from the window's top left corner.

### Layers

From the furthest, all 10 behind the dots and over one another in this
order (0x69fa60):

1. **The land's picture.**
2. **What's unknown**, a black picture of 128 by 128 with a pixel for each
   cell of the register (0x6acbe0). A cell that's seen or sensed now is
   clear, one that has been is half dark, and the rest is black. Each row,
   and then each column, is blurred: half of a pixel, and a quarter of
   each of those beside it, which are 0 past the ends.
3. **What the camera sees**, a yellow fan from the camera's place to 11
   points of the screen's edge, 9 along its top, as far down as the panel.
   Each is where the line from the camera there first meets the ground, or
   the furthest the stage shows if it doesn't.

The dots are over them: one square each, left out if it's outside the
window. A dot is white if its unit is selected; the command can also ask
for one in yellow for this time only.

### Lines against the ground

To find where a line meets the ground (0x6a8600; the Height Map's `0x14`)
the program goes along it a step at a time, for as far as the land's
diagonal, until it's under the ground, and then halves the last step as
often as it's asked to, 8 times for the radar. A line that starts under
the ground first has to come out. A step of the radar's is a 16th of the
way to the furthest point.

To tell whether two places see each other (0x6a8c10; `0x1e`) it looks at
every so many units along the longer of *x* and *z*. Between two places
with the same *x* or the same *z* it doesn't look at all, and says they do.

### Between stages

A point of one stage is put into another's through the screen (0x742670):
how far it is across and down, and how far along from the least to the
furthest depth. With perspective that's the distance ahead over the
furthest; without, it's counted from the least. So a flat stage's furthest
depth is the other's furthest, along the same line of sight.

### Pictures by their names

How a picture is drawn can go by the start of its name (0x724f8c): `ad_`
is added to what's behind it, and `a2_` is only how much of a colour
shows, as a font's picture is (0x67f286); `sb_` is in
[shadows.md](shadows.md). The view's is an `a2_`.

## In Reluva

`world/radar.cpp` works out where things are and gives its stage the
triangles; `commands/radar.cpp` has the commands. It's put together for
each picture rather than each frame, so the view follows the camera. The
picture of what's unknown is made again only when that has changed.

## Sources and checks

- Worked out from `focom.exe` 1.0 at the addresses above.
- The window was compared with the hosted program's own at about the same
  moment of the first tutorial: the same part of the land is known, and the
  view has the same shape and shading. The units had walked a little
  further in one of the two.
- `gamepp.unit.radar` has the places, the layers and a point between two
  stages; `gamepp.unit.landscape` the lines.

## Open questions

- Who sets a dot to be yellow for once, and when.
- What a radar that's turned would look like: the command is given an
  angle, which the program doesn't use.

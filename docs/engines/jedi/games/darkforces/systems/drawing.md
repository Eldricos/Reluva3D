# Dark Forces: how a level is drawn

> **Status:** done · **Code:** `src/engines/jedi/world/` · **Checked against:** the original's own code, in 2,193 places of all 14 levels · **Confidence:** confirmed unless marked

## Overview

The program draws a level in 320 by 200 pixels of the level's palette, all in
software. It starts in the sector the camera is in, draws that sector's walls,
then its ceiling and floor, then every sector seen through its openings, each in
the same way, and last what stands in it.

This page is about a picture of a level at rest: its shape
([lev.md](../formats/lev.md)) and what stands in it ([o.md](../formats/o.md)).
What moves, the weapon in the player's hand and the status bar aren't in it.

## How it works

### Numbers

Distances have 16 bits of whole and 16 of fraction. A product drops what doesn't
fit downwards, and a quotient towards 0. Sums that are too large wrap round. A
whole turn is 16,384, with 0 along z and a quarter along x. Sines, cosines and
tangents are tables (`0x89ef0`, `0x89f91`), and square roots are worked out
digit by digit (`0x8a0a4`). Reluva does the same, as one bit can move an edge by
a pixel.

### The camera

At `0x50294`. It's 5.8 over the player's feet (`0x30b9e`). The screen is 160
pixels off and 320 wide, so a place x to the side and z ahead is at column
160 + 160 × x / z, and heights go the same way about row 100. One row at the top
and one at the bottom are left black.

Looking up or down doesn't turn the picture, but moves it: the row level with the
camera goes down by 160 times the tangent.

### Walls

For each sector the first time it's seen in a picture (`0x51f30`):

- A wall seen from behind is passed over. One that goes past the sides of the
  view is cut there, and what's nearer than 1 is moved off to 1.
- Its ends give its first and last column. What is worked out for each column in
  between is its distance and its place on the texture.

Of the walls in the way of each other, each column keeps the nearest
(`0x5260c`). They're put in order from left to right and drawn
(`0x51644`). A wall is one of five kinds, each with its own drawing:

| Kind | At | What's drawn |
|---|---|---|
| Solid | `0x534c8` | The middle, from ceiling to floor |
| Opens on a sector with a higher floor | `0x53d94` | The bottom |
| With a lower ceiling | `0x54970` | The top |
| With both | `0x55534` | Both |
| With neither | `0x56500` | Nothing |

- **The texture** starts at the foot of each part and at the wall's left end, 8
  of its pixels to a distance of 1, moved as the level says, and repeats.
- **A sign** is drawn once over the bottom part, or the middle, or the top where
  there's no bottom.
- **An opening with a middle texture** gets it after all that's seen through it
  (`0x53130`), colour 0 see-through in a texture that has holes.
- **Which parts a wall has** is worked out from the heights on both sides, when
  they change (`0x5a834`, `0x5a888`), for a wall and the one it names as its
  mirror together. The mirror gets its parts from these two sectors, even where
  it opens on a third, as some do in four levels
  ([lev.md](../formats/lev.md#walls-that-face-another)).

### Ceilings and floors

By rows (`0x8b2b0`, `0x8b7b4`), between the walls' feet and heads. The texture is
64 pixels each way, 8 to a distance of 1. The pixels go to the card's memory four
at a time from the right. What's left over at a row's start is drawn last, with
one pixel of the texture passed over and the next used twice (`0x7b780`), or not
twice in full light (`0x7d58a`). It shows as up to three columns that are a pixel
off, at the left end of a row.

### Skies

A sector with a sky for its ceiling, or a pit for its floor, has its texture
drawn upright there (`0x8d0e8`, `0x8d314`), in full light. It doesn't move as the
player walks, only as they turn: by the level's `PARALLAX` for a whole turn, and
up and down by the other number. Across the screen a whole turn is always 1,024
pixels, whatever the level says (`0x8b240`, which is run before the level is
read).

Where a wall opens from one such sector on another with the sector flag for it,
there's no upper part, or lower part, between them. With flag `0x400` the sky
ends, and the pit starts, at the row level with the camera and not at the walls
(`0x8d550`, `0x8d770`).

### Openings

At `0x506a0`. An opening is a window of its own: columns, and in each the rows
between its upper and lower parts, cut to those of the window it's in
(`0x51378`, `0x5155c`). The sector behind is drawn in it. The wall being looked
through is passed over in the sector behind, so that nothing goes back and forth;
and there are never more than 40 windows one through another.

There's room in a picture for 384 pieces of wall and 128 openings; what comes
after isn't drawn.

### Light

At `0x50ef8`. A sector's light is 0 to 31. In 31 everything has the picture's own
colours. In less, a colour goes by the level's colormap
([cmp.md](../formats/cmp.md)) at a strength of

light − z / 16 − z / 32, each cut off to a whole number,

but no less than light / 2 + light / 4 + light / 8. A wall's own light is then
added. Sprites and floors have none.

**The headlight, and the weapon as it's fired,** light what's near (`0x2e2c0`). Such a
light is up to 31, for the headlight 64 times the battery's whole, and 33 to 40 for
a weapon's flash. At z it's that less the byte of the colormap's last 128 for
4 × z; where that's more than the sector's light, it takes its place above. The
brighter of the two counts.

### What stands in a sector

At `0x517a0`. Of what's in view, up to 128 things are drawn, the farthest first
(`0x5192c`): models by how far they are, and others, or a model with another, by
their depth. Models whose file has `_` in its name are drawn before all else
(`0x58160`): they are bridges and gratings. Of things as far as each other, which
goes first is as the program's sorting leaves them (`0x989f8`).

Every column has a depth: the wall's there, or the nearest thing seen through an
opening. A thing is drawn in a column where it's nearer. That's by column and not
by pixel, so a thing beside a low wall is hidden, or not, as a whole.

A thing seen through an opening may stick out over its top and bottom, but not
over a ceiling's edge that hangs lower on the near side, nor a floor's that rises
higher there.

### Sprites

At `0x4c2dc`. A sprite always faces the camera. Which of its 32 sides is seen
goes by the direction from it to the camera and which way it's turned. 10 of its
pixels go to a distance of 1, times its action's own width and height
([wax.md](../formats/wax.md#behaviour)). It's in one light all over, that of its
place.

### Models

At `0x59298`:

1. Its vertices are turned and moved to where it is.
2. The polygons seen from their front are sorted by the mean of their corners'
   depths, and drawn from the farthest (`0x597e4`). There are no depths within a
   model, so polygons that go through each other look as the order has it.
3. Each is cut to the view (`0x5f934`) and put on the screen, its corners on
   whole pixels.
4. It's coloured in by columns, by its shading ([3do.md](../formats/3do.md#shadings)).

**Light.** Three lamps shine on every model, along the level's x, y and z
(`0x8e424`). Each gives a surface as much of the sector's light as it faces it.
The most of that and of the sector's own is taken, then less with distance, as a
wall's (`0x59ae0`, `0x5f654`). A shading that goes from corner to corner has a
light for each vertex, by the mean of its polygons' directions, and is drawn with
every other pixel half a level darker, which smooths it.

**`PLANE`** is drawn as a floor or a ceiling is (`0x5f1ac`), with the texture
where the sector's floor would have it, not where the file has its corners. Where
the texture has holes, colour 0 is see-through.

**`VERTEX`** makes all the model dots: a pixel for each vertex, in the first
polygon's colour (`0x59c98`).

### Less detail

- **Graphic detail** 1 and 2 have every other, or every fourth, column worked out, and drawn as wide as two or four
  (`0x5dfd0`, `0x5e10c`).
- **Ship detail** is the models' (`0x594f2`). At 1 those shaded from corner to corner lose their textures, at 2 all
  but `PLANE` do, and at 3 they have one shade to a polygon.

## In Reluva

### Larger and wider

*Picture Size* and *Widescreen* are Reluva's own. At 320 by 200 the drawing is that above, in the original's numbers.
On any larger or wider screen (`ScreenSize`, `src/engines/jedi/screen.h`) the same drawing is done in floating point
(`Fine`), as 16 bits of fraction would show as steps in the edges:

- **Size:** 2, 3, 4 or 6 times as many pixels each way. The textures, sprites and light are the game's own, with
  no smoothing.
- **Width:** 356 columns for 16:9 and 474 for 21:9, times the size. Heights and the middle are as before, and more is
  seen at the sides. The original's 320 are 16:10, as its pixels are shown square.
- **What's cut off in front** is nearer than 1/64 and not 1, or walls beside the player would come apart
  at the sides of a wide screen.
- **There's room** for more pieces of wall and openings than in the original, as more are in sight.

### The code

- `loadScene` (`src/engines/jedi/world/scene.h`) puts a level together from its
  files into a `Scene`, and `SceneRenderer` (`src/engines/jedi/world/renderer.h`)
  draws it from a `Camera`.
- `MissionPlay` ([moving.md](moving.md#in-reluva)) shows a mission by the
  player's eyes, and in greys behind the menu.
- The data viewer's *Views* page goes about in the levels.
- `reluva-tool jedi frames <install> <level> <place>...` draws one from any
  place, and tells its checksum; with `--scale` and `--wide`, a larger or wider one.
- Where it knowingly differs is in
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#not-yet-as-the-original).

## Sources and checks

- **Larger and wider:** in 350 views of all levels, 344 were as the original's size at 3 times it but for the edges of
  things. In the other six the camera was on a wall or within 1 of it. The middle of a wide picture is the ordinary
  one. Looked for in 2,100 views, places that nothing was drawn on were in 7 of the larger pictures, and in 37 of the
  original's size. By the tests: `jedi.unit.extras`.
- **Where the facts come from:** `DARK.EXE` at the addresses given. No other
  rebuild was looked at ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#ground-rules)).
- **How it was checked:** the original's memory was saved in DOSBox at the start
  of each level, and its own drawing then run on that, on an emulated processor,
  with the camera put wherever wanted and everything standing where the files
  have it ([how](../REVERSE_ENGINEERING.md#methods)). Reluva drew the same from
  the same places, and every pixel was compared:

  | Places | Compared | The same in Reluva |
  |---|---|---|
  | Anywhere in a level, with nothing standing in it | 576 | All |
  | Anywhere, with all its objects | 589 | All |
  | Near an enemy, item or model, looking at it | 1,028 | All |

  Left out were four places where the original stops, places within half a unit of a wall, and the parts of a picture
  with a land mine, or with one of 10 objects whose looks the saved memory didn't
  have. What differs in those is in
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#bugs-fixed).
- **Its parts:** the square root, angles, turns and sorting were each compared
  with the program's own on hundreds to thousands of numbers, and the levels'
  walls, lengths, objects and models with those in the saved memory.
- **By the tests:** `jedi.unit.world`, on a level made in the test; and
  `jedi.gamedata.frames`, on four places of each level that were the same as the
  original's ([TESTING.md](../TESTING.md)).
- **On the screen:** the original itself, running in DOSBox at the start of the
  third mission with the menu open, shows the same as Reluva there in every pixel
  but the gun, the status bar and the pointer.
- **Smaller and plainer:** 800 pictures at the ten screen sizes, of which 799 were the same and one had 16 other
  pixels, on RAMSHED at size 6; 20 at each ship detail, all the same. With less graphic detail they aren't
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#not-yet-as-the-original)).
- **What moves:** pictures taken while the original's own code played, with the
  headlight, the goggles and shots, are the same in every pixel too
  ([display.md](display.md#sources-and-checks)).

# Game++: what the scripts show

> **Status:** partial · **Code:** `src/engines/gamepp/scene/`, `src/engines/gamepp/commands/pictures.cpp`, `src/engines/gamepp/commands/models.cpp` · **Checked against:** the hosted game's front end and first tutorial · **Confidence:** confirmed unless marked

## Overview

The scripts build what's on the screen from stages, lights, models, flat
objects and text, through the commands of RE3D's libraries. This page is
what the front end uses of it, and the first tutorial's units and effects.
The land and the sky are in [landscape.md](landscape.md), the radar in
[radar.md](radar.md), what's under units in [shadows.md](shadows.md), and
smoke and sparks in [particles.md](particles.md).

## How it works

### Stages

A stage is a number, with a camera and lights of its own. The active ones
are drawn one over another from the lowest order to the highest, each with
depths of its own.

| Command of `0x3ac` | What it sets |
|---|---|
| `0x50000` | A stage's order |
| `0x5000a` | Whether it's active |
| `0x5001e` | Its camera, a Transformation: three rows (right, up, ahead) and a place |
| `0x50023` | Perspective: whether the width is given, or the height; and half of it, at a distance of 1 |
| `0x50024` | None: the same, but the whole of it |
| `0x50028` | The nearest and furthest it shows |
| `0x50037` | Another stage, whose camera and lens it has |

The picture is 4 across to 3 down. The flat stages of the front end are
3200 by 2400 units, whatever the screen's size, and the mouse is given in
the same.

### Lights

A light is ambient, directional or a point (`0x225`/`0x0`, `0x5`, `0xa`),
and belongs to the stages it's added to. A vertex's colour is its
material's times the sum of its lights', and its material's glow, each at
most 1; by an ambient light it's the material's own ambient colour. A
point light of radii *i* and *o* gives at a distance *d*, up to *o*:

```text
1 / (1 + 16 d² (o - i) / (o (o + i)²))
```

So with *i* and *o* the same it's as bright all the way. The formula is
*(inferred)* from what the original gives Direct3D for its lights, which
is the fall-off by *d²* alone:

| *i*, *o* | Given |
|---|---|
| 0, 1 | 16 |
| 0, 20000 | 4e-08 |
| 5, 1000 | 1.5762e-05 |
| 500, 500 | 0 |

No other kind of pair stays in use: a few lights are made with one, and
given two equal ones at once.

A light can be moved (`0xa0000`), given other radii (`0xa000f`), or a
colour and how many times it (`0xa0006` *(inferred)*).

A Color is four bytes, red first; red, green and blue go to 127, alpha to
255 (0x8703f0 is white). In a flat object they're doubled, so that 127 is
254 of 255.

### Models

An instance (`0x21f`) shows a model in a stage: where it is, a frame of an
animation, between two of them too, how much it's faded, and materials of
the scripts' own instead of the model's by their numbers in it. What's
solid is drawn first, then what's seen through from the furthest. Only
triangles facing the camera are drawn, unless the material is for both
sides ([rto.md](../formats/rto.md#a-material)).

An instance can show an object (`0x220`) instead: a file's model, or a
list of parts, each some corners, how they're joined, and a material. It
can have further models, each from a distance of the camera on, given
squared. The distances are times the detail that the player's options set
(`0x389`/`0x1e0014`, 0x862748). `0x21f`/`0x140016` has the triangles facing
away drawn instead, for what a script has mirrored.

What moves it is an animation (`0x222`) of up to two others: the first,
the second, or both mixed, by how much of the second. Each has its own
rate and start: its frame is the instance's times the one, plus the
other. A script can turn a joint too, a unit's turret for one, before the
animation does (0x7651d0).

A mount's place is asked for in the world (`0x21f`/`0xc0005`), after the
animation and the turns, or its place with which way it's turned
(`0x21f`/`0xc000a`), which is how a rider sits on a beast.

### What the mouse points at

A script asks for the part of the screen that an instance fills
(`0x21f`/`0x14002d`), in the units of a stage it names, and looks whether
the mouse is there: so a unit is pointed at, and chosen with a box drawn
by the mouse. The instance has to have been told before that it's asked
for (`0x21f`/`0x140028`).

The program starts with no part before each picture (0x7553b5), and
Direct3D's own count of what it draws, its clip status, widens it: what's
off the screen isn't in it. It's then taken from pixels to the stage
(0x638d50, 0x66a5d0), in whole numbers.

### Shapes that scripts draw

An object's corners and lines can come from the scripts, by the names of
their own events, before each picture:

| Event | What it does |
|---|---|
| 12 | Says whether there's anything to draw (`0x3ac`/`0xf0000`); if it doesn't, nothing of them is, as the box round a unit that's no longer chosen *(confirmed)* |
| 13 | Gives a list's corners: how many, their places, colours and places in the texture |
| 14 | Joins them: lines, triangles, squares of four, sprites, and ribbons |

The list's number is value 10 of the last two. Colours and places in the
texture are one for each corner or one for all (0x5afeb0). A sprite is a
picture about a corner, turned to the camera: a width and a height, each
from its middle to its sides, and an angle (0x74fca0). A ribbon goes from
one corner to another, its flat side to the camera, with a width at each
end and how much of the texture that is: the bolts of blasters.

For neither to sink into what it lies on, a sprite is brought nearer to
the camera by a third of its width and height together (0x74fca0), and an
end of a ribbon by 0.66 of its width (0x7509a0), and made smaller to look
as large as before.

A material (`0x223`) has a colour, one for the light from all round, one
of its own light, a texture, and how it's laid over what's behind: by its
alpha, or added to it, which a picture's name alone can say
([radar.md](radar.md#pictures-by-their-names)). Its picture can slide, as
water's does (`0x223`/`0xf0008`): so much across and down in a frame of the
textures' own clock, which a script sets (`0x389`/`0x1e001e`, 0x6d8511). A shape has no normals, so one that's lit takes
only the light from all round *(inferred)*.

How much of the light reaches an instance (`0x21f`/`0x140041`) is taken as
a multiplier *(guessed)*: the scripts only ever give 0, for the black
land beyond a map.

### Flat objects

A flat object (`0x221`) is a depth, the larger the nearer, and a list of
groups: rectangles, with or without a texture, lines, and text. Each is
shown or not by itself. A rectangle can be turned about its middle
(0x696290). A line is one pixel wide at 640 by 480.

### Text

A character takes its width, as a whole number, and then a gap: a share
of the characters' height, 2/37 of it (0x7d366c). A character the
font hasn't is a space (0x692d10).

Text in a rectangle is broken into lines (0x4db590): at the last space
that fits, or where the text has a new line. A word too long by itself is
broken where it no longer fits, and the letter there is lost, as the space
would be. To measure a line for this the program adds 2 pixels after each
character, not the gap, in whole numbers (0x693240). Lines are the
characters' height and 2 pixels apart, and the rectangle's bottom is then
put where the last of them ends, for the script to read (0x692c1c). What's outside the clipping
rectangle isn't shown.

A font's picture is how much of the text's colour shows, by its brightest
channel.

### What goes with its object

An instance, a light or a flat object lives as long as an object of the
scripts has its number in a variable *(inferred)*: the front end makes its
buttons again and again, and takes none away.

## In Reluva

- `scene.cpp`: the stages and what's in them, and what they come to: lists
  of lit triangles, in order.
- `text_layout.cpp`: where each character goes.
- `draw.cpp`: draws them with `gfx::Renderer3D`; `paint.cpp` without a
  GPU, for the tests, the tool, and a system without 3D.
- `pictures.cpp` and `models.cpp`: the commands.
- `shape.h`: what the scripts' own shapes are made of.

## Sources and checks

- **Where the facts come from:** the program's code at the addresses
  given, and the hosted game's pictures.
- **How it was checked:** pictures of the same screens from the hosted
  game and from Reluva, the average of their difference over blocks of
  the picture, of 255: main menu 1.5, players 0.9, a new player's name
  1.2, a player chosen 1.1, single player 1.3, skirmish 1.0, rebel
  missions 1.2, the multiplayer connections 1.2. The imperial missions,
  saved games, the exit question, the credits and the Empire's briefing
  room were compared by eye. The GPU's picture (Vulkan, in software) is
  within 0.12 of the one painted without. The tutorial's orders before it starts were
  compared by eye, and so were the boxes round a mission's chosen
  troopers, which go when another is chosen. `gamepp.unit.scene`, `gamepp.unit.models` and
  `gamepp.gamedata.menus` keep to it.
- **Confidence:** as marked; of a mission, only its orders and those boxes were compared.

## Open questions

- When the program takes away what no object has any more.

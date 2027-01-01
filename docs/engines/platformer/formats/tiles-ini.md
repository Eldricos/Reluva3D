# Platformer: the tiles and what they do (`tiles.png`, `tiles.ini`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/tileset.cpp`, `src/engines/platformer/render/view.cpp` · **Checked on:** the engine's own tiles · **Confidence:** Reluva's own

## Overview

A game's tiles are a picture, `tiles.png`, cut into squares of 16 x 16
pixels, numbered from 0 at the top left, row by row; and `tiles.ini`,
which says what each does. Without a `tiles.png` of its own a game uses
the engine's tiles and their settings, and a `tiles.ini` beside them isn't
read ([art.md](../systems/art.md)). Up to 4096 tiles.

## Layout

### tiles.png

Any PNG, its width and height multiples of 16 (what's left over is
unused). Tile 0 is always empty, whatever the picture has there. A pixel
whose alpha is under 128 is clear, and one of 128 or more is drawn as it
is: nothing is drawn half see-through.

### tiles.ini

A `[tiles]` section with a line for each tile that does something, its
number then `=` and words between spaces:

| Word | What the tile does |
|---|---|
| `solid` | Solid from every side |
| `top`, `bottom`, `left`, `right` | Solid from that side only: `top` alone is a floor the player can jump up through |
| `slope=<s>` | A sloped floor, from one side of the tile to the other: `up` (rising to the right, the full tile), `down`, or half a tile, `up-low`, `up-high`, `down-high`, `down-low`. With `top` |
| `kind=pole` | A pole to climb |
| `kind=hazard` | Fatal to touch: spikes, fire. A solid one kills the player pressed against it |
| `kind=ice` | Slippery: the player slides on it |
| `kind=conveyor-left`, `kind=conveyor-right` | Carries the player, and enemies, standing on it that way. With `top` or `solid` |
| `kind=spring` | Throws the player standing on it up, or bounces the pogo stick off it as high. With `top` or `solid` |
| `kind=water` | Swum in: the player walks and sinks slowly, and jump is a stroke up. Not solid, and mostly drawn `front`. For fatal water, give its tiles `kind=hazard` instead |
| `kind=breakable` | Broken, in four pieces, by a shot meeting a solid side of it, the pogo stick landing on its top, or a bomb's blast reaching its middle. With `solid` or the sides it's broken from |
| `kind=blast` | Broken as a breakable tile is, but only by a bomb's blast ([objects.md](../systems/objects.md#items-to-carry)): a wall shots and the pogo stick don't open. The engine's tiles have none; a game gives its own tiles this kind. In a game without bombs, a wall for good |
| `kind=ladder` | A ladder, climbed up, down and along ([physics.md](../systems/physics.md#ladders-and-vines)). One with no ladder tile above it is its top: a floor from above, as `top` is, for the players, enemies and all that falls, and jumped up through from below. Not solid; the rest of it is passed through |
| `kind=vine` | A vine, or a net or chain, hanging: climbed as a ladder, but held by the hands, and with no top to stand on |
| `kind=slick` | A wall that can't be clung to, in a game with `wall_cling` ([physics.md](../systems/physics.md#clinging-to-walls)): polished metal, ice. With `solid` or its sides; otherwise as `kind=none` |
| `front` | Drawn in front of the player and the objects: grass tufts, bushes |
| `anim=<tile>:<ticks>` | Turns into that tile after so many ticks, 1 to 6000: a loop of frames, each naming the next |
| `light=<pixels>` | Lights a dark level round it, so far, 1 to 256 ([lvl.md](lvl.md#effects)); drawn alone, it changes nothing of the play |

```ini
[tiles]
1=solid
10=top
16=top slope=up
22=kind=hazard
23=kind=hazard anim=24:14
24=kind=hazard anim=23:14
96=solid kind=conveyor-left anim=97:6
101=kind=water front anim=102:30
104=solid kind=breakable
```

A tile not listed does nothing: scenery, which the player passes in front
of. A line for a tile past the picture's end, or an animation into one, is
passed over, so that a picture made smaller keeps the settings of the
tiles it still has. A tile number no picture has (0, which is always
empty, or 4096 and over), or a word not in the table, refuses the whole
file: no tile takes its settings from it, and the game logs the line, as
the editor's Check shows it.

### Groups

After `[tiles]`, a `[group <name>]` section for each tile group: tiles
that go together, such as a ground's top, ends and inside, which the
editor paints with, picking each place's tile by its neighbours
([editor.md](../systems/editor.md#tile-groups)). The game itself doesn't
read them. The name is 1 to 32 characters, no two groups alike, up to 64
groups. Each line is one of:

| Line | What |
|---|---|
| `<neighbours>=<tiles>` | A rule: the tiles it gives a place whose neighbours are as it says. The first rule that fits gives the tile; a place none fits keeps the one it has |
| `joins=<tiles>` | Tiles that count as the group's beside it, without being its own: a ground next to another, a crate in it |
| `edge=open` | Past the level's edges is not the group's: what reaches the edge gets its edge pieces there. `edge=group`, as without the line, has the group go on past the edges |
| `<letter>=<condition>` | A letter, `A` to `Z`, that the group's rules can ask of a neighbour, each letter once: `tile <tiles>`, one of those tiles; `group <name>`, a tile that group counts as its own, its pieces or what it joins; `solid`, a tile solid from every side; `empty`, no tile |

`<tiles>` is tile numbers between spaces, up to 64. A rule's tiles are
picked among by the place, the same each time: one listed twice comes up
twice as often. `<neighbours>` is four characters, for the sides, from
the top round to the left (up, right, down, left), or eight, the four
corners after them, from the top right round (up-right, down-right,
down-left, up-left): `1` where the neighbour must be the group's (one of
its rules' tiles or what it joins), `0` where it mustn't, `*` either way;
a letter of the group's, in capitals, where the neighbour must be as its
condition says, and in small letters where it mustn't. Past the level's
edge, `1` and `0` go by `edge`, and a letter asks of the tile at the
nearest place inside the level: the place's own, beyond its side.

```ini
[group Grass]
joins=6 9 16 17
P=group Pole
P***=3 2 2 2 2
00*0=61
0**0=4
00**=5
0***=1
****=3 2 2 2 2

[group Inside Corner]
1*1***0*=40
****=41

[group Pipe]
S=solid
E=empty
*S*e=70
****=71
```

Grass: a pole's piece above, dirt, the pole's foot covering it; open
above and both sides, a column's top; open above and left, its left
end; open above and right, its right end; open above, its top; anything
else dirt, with stones in one place of five. A rule of `1*1***0*` fits
a place with the group above and below it and not at its bottom left.
Pipe's `*S*e` fits a place with something solid to its right and
something, whatever it is, to its left.

A group's letter names another group by its name, which needn't be
before it in the file, or be there at all: a letter for a group that
isn't there never holds, nor does one the group hasn't (so a rule with
it in capitals never fits, and in small letters it asks nothing of that
neighbour), and Check names both. The rules that have no letters fit as they did before letters
were, so a tiles.ini without them picks as it did; a reader from before
letters refuses a file whose groups have them.

The 16 ways the four sides can be, and the 256 of all eight, are each
given a tile by the first rule they fit, so `****` last gives every
other one a tile. A tile past the picture's end is left out of a group,
as an animation into one is, and a rule or a `tile` letter left with no
tiles is dropped (the rules keep the letter, which, the group's no
longer, never holds, as it didn't with no tiles; the file can't say a
list of none); a
line not in the table, a tile number no picture has, a letter twice, a
condition not one of the four, two groups of one name, or a name too
long refuses the whole file. A file from before
groups is read as it was, with none; a reader from before them passes
the sections over.

The engine's own tiles have groups for its grounds, pole, lava and water
([art.md](../systems/art.md#the-tiles)); `export-art` writes them, and a
game that saves its tiles in the editor gets them with the engine's
tiles.

## Behaviour

What the player does on each kind of tile is in
[physics.md](../systems/physics.md). Tiles do what they do in the front
plane only; the back plane is drawn and nothing more. A level's edges
left and right are walls; above and below they are open, and below is a
fall out of the level ([physics.md](../systems/physics.md#hazards)).

## In Reluva

`parseTileInfo` and `writeTileInfo` (`src/engines/platformer/formats/tileset.cpp`),
with the groups as `TileGroup`, their rules as `TileRule` and their
letters as `TileCondition`, and Check's problems with them from
`tileGroupProblems`; the editor's painting with them is `autotile`
(`src/engines/platformer/editor/autotile.cpp`);
`Art::load` (`src/engines/platformer/render/view.cpp`) reads both files.
The editor sets each tile's settings and groups and saves `tiles.ini`, then reads
it back as the game will; for a game using the engine's tiles it saves
them as `tiles.png` first, so that the settings go with the tiles they're
for. Its Pixels panel draws a tile's picture and saves `tiles.png`,
and adds rows of clear tiles to it, `tiles.ini` left as it was
([editor.md](../systems/editor.md#adding-tiles)). A `tiles.png` or
`tiles.ini` it couldn't read is saved over only once the maker says to
([editor.md](../systems/editor.md#tiles)). Saving `tiles.ini`, it keeps
its comments with the tile's line, group or section they come before
([editor.md](../systems/editor.md#comments)); a section other than
`[tiles]` and the groups isn't read, and isn't written back.
`reluva-tool platformer export-art` writes the engine's own.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` writes and reads back
  settings, each kind by its word, and the engine's own tiles' whole tiles.ini, refuses a file
  with a bad line whole, and passes over lines for tiles past the
  picture's end; `platformer.unit.editor` sets an animation in the editor,
  saves it and reads it back, with the picture made smaller and from an
  editor opened afresh, and asks before saving over a tiles.ini it
  couldn't read; the physics tests play on them; `platformer.unit.effects`
  writes and reads back a tile's `light`, its ends, and refuses one out of
  range.
  `platformer.unit.items` breaks a breakable and a `kind=blast` tile with
  a bomb, and doesn't break the blast tile with a shot.
  `platformer.unit.climbing` reads and writes back `ladder`, `vine` and
  `slick`, and plays each: a ladder's top stood on by the player and
  walked over by an enemy, a vine climbed to its ceiling, no clinging to
  a slick wall.
  `platformer.unit.autotile` writes and reads back groups, their
  patterns of sides and corners, joins and edges, and the engine's whole
  tiles.ini with its groups, reads a file without groups as before,
  passes over tiles past the picture's end, and refuses a file with a
  bad group line whole; it checks each of the 16 ways the sides can be
  against the grass group, and the engine's grass, pole and lava groups
  against every such tile of the sample's levels. Its `letters` case
  writes and reads back each condition and patterns of letters on the
  sides and corners, drops a `tile` letter of tiles all past the
  picture's end and writes back what it read, refuses a letter twice
  and bad conditions, picks by
  each condition and its not, takes past the level's edge as the place
  nearest inside, and finds each of Check's problems with them, and none
  in the engine's groups.

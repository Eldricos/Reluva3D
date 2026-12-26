# Platformer: levels and world maps (`.lvl`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/level.cpp` · **Checked on:** the sample game's five levels, and the unit tests' · **Confidence:** Reluva's own

## Overview

Each level and each world map of a game is a text file in its `levels/`
folder, named with up to 64 letters, digits, `-`, `_` and `.`, not
starting with `.` or with two together (`meadow.lvl`); the game can't
use a file named otherwise. game.ini's `start` names the first
([game-ini.md](game-ini.md)); maps' entrances and levels' `next` name the
others. The level editor writes them ([editor.md](../systems/editor.md));
they can be changed by hand as well.

## Layout

Lines of `key=value` in `[sections]`. Blank lines, and lines starting
with `#` or `;`, are left out. Spaces at a line's ends don't count, and
a UTF-8 byte-order mark at the start of the file is skipped.
A file is read whole or not at all: any line it can't take refuses it,
with the line's number.

### [level]

| Key | Value | If it isn't there |
|---|---|---|
| `name` | The level's name, as the game shows it | Untitled |
| `kind` | `level`, or `map` for a world map | `level` |
| `width`, `height` | In tiles, 1 to 1024 | Needed: the file is refused |
| `sky` | The colour behind every tile, `#rrggbb` | `#000000` |
| `music` | A file in `music/`: MIDI, a tracker module or a recording ([sound.md](../systems/sound.md#music)) | None; a map plays game.ini's `map_music` |
| `backdrop` | A layer of the backdrop: a `.png` in the game's folder, then its settings ([below](#backdrops)); one line a layer, up to 8, the farthest first | None |
| `next` | The level after it, in a game without a world map | None |
| `final` | `1`: leaving it by its exit wins the game | `0` |
| `par` | Seconds to finish it in, up to 36000, for a time bonus at its exit ([front-end.md](../systems/front-end.md#finishing)); `0` for none | `0` |

`music`, `backdrop` and `next` are file names as the game takes them,
like a level's own; another name refuses the file.

#### Backdrops

Behind the tiles, over the sky, each `backdrop` line is a picture that
moves as the view does, at a speed of its own, for depth: far mountains
slowly, nearer hills faster. After the file, any of these, between
spaces, each only when it isn't the default:

| Setting | Value | Default |
|---|---|---|
| `speed` | Across, in percent of the tiles' speed, 0 to 200: 0 stays put, 100 moves with the tiles | `50` |
| `vspeed` | Up and down, the same | `50` |
| `anchor` | `top`: its top where the level's top is, moved up and down at `vspeed`; `bottom`: its foot where the level's foot is, the same way, so that at `vspeed=0` it stays at the screen's foot | `top` |
| `y` | Pixels further down from its anchor, -4096 to 4096; less than 0 is up | `0` |
| `repeat` | `both`: over the whole view; `across`: one row of it, across; `none`: one picture | `both` |

A layer's top left on the screen is, across, `-(view x * speed / 100)`;
up and down, `y - view y * vspeed / 100` from the top, or for `bottom`
the screen's height plus `(level's height - view y - screen's height) *
vspeed / 100`, less the picture's height, plus `y`; each division of
whole numbers, toward 0. The layers are drawn in their order, the
farthest first, each repeated from there as it says. `backdrop=sky.png`,
with no settings, is half speed both ways, repeated both ways; an empty
`backdrop=` is none. A picture that isn't there draws nothing
(Check names it). A ninth layer, a setting it doesn't know, a value out
of range or a picture's name the game can't use refuses the file.

```ini
backdrop=sky.png speed=0 vspeed=0
backdrop=hills.png speed=25 vspeed=0 anchor=bottom repeat=across
backdrop=trees.png speed=75 anchor=bottom y=-16 repeat=across
```

Other keys are kept, unused: the editor writes them back as they were,
after the keys it knows, so that a later version's settings outlive a save.

### [background] and [foreground]

The two planes, the back one scenery and the front one what the player
stands on ([tiles-ini.md](tiles-ini.md)): a line for each row, top first,
of tile numbers between spaces, 0 for none. `<tile>*<count>` is the tile
that many times. A row must be exactly as wide as the level, and a tile
one the game's tileset has.

```ini
[foreground]
0*40
6 0*38 6
1*40
```

### [objects]

A line for each object, in the order they were placed: its type, the
tile of its top left, its size in tiles where it has an area (a door, a
bridge), then its properties as `key=value`, a value with spaces or `=`
in "double quotes" with `\"`, `\\` and `\n` in them. A value is at
most 4096 characters once its escapes are read (`\n` is one, a line
break); a longer one makes the line unreadable. A sign's message keeps
its line breaks this way, and the editor's text box types no more.

```ini
[objects]
start 2 11
sign 6 11 text="Welcome to the valley!"
door 30 9 1 3 color=red id=door1
```

An object outside the level, or an area that doesn't fit in it, refuses
the file. The types and what each property does are in
[objects.md](../systems/objects.md); a property a type doesn't take is
kept, unused. Up to 20000 objects.

### Other sections

A section other than these four is kept, unused, and the editor writes
it back whole at the end of the file. The editor keeps comments with the
line, object, row or section they come before, and lays out blank lines
its own way ([editor.md](../systems/editor.md#comments)); a level it
writes new has no comment but its own first line.

## In Reluva

`parseLevel` and `writeLevel` (`src/engines/platformer/formats/level.cpp`)
read and write it; the editor saves it through `saveLevel`, which writes a
new file and then puts it in place, so a level is never left half
written. `checkLevel` (`src/engines/platformer/game/objects.cpp`) names
what a game would play around: no start, a link to no object, an object
of a map in a level, a level that isn't there, a value a property can't
have, a door nothing opens; `checkGame` adds what a level's music,
backdrop and `next`, and the game as a whole, would get wrong
([objects.md](../systems/objects.md#checking-a-game)).
`reluva-tool platformer check` runs them on every level of a game, and
`reluva-tool platformer render` draws one into a picture.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** the unit tests write levels and read them back
  the same, and refuse cut-short and damaged ones (`platformer.unit.formats`),
  and write every backdrop setting, read the single old `backdrop` key as
  one layer, refuse bad settings and a ninth layer, and draw layers at
  their speeds, anchors and repeats (`platformer.unit.view`);
  the sample's levels are written, read and checked by the engine test.

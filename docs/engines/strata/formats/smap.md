# Strata: maps (`.smap`)

> **Status:** decoded · **Code:** `src/engines/strata/formats/map_file.cpp` · **Checked on:** the demo's three maps, and maps made in the tests · **Confidence:** from the code unless marked

## Overview

A map is a text file in a project's `maps/` folder, named for the map:
`maps/map01.smap` is the map `map01`. A name is 1 to 32 letters, digits,
`_` and `-`. The editor reads and writes these files; they're plain
enough to change by hand, or with a script, and to keep in version
control, as a change to a map is a change to a few lines.

The map is made of **vertices** (points), **walls** (lines between two
vertices) and **sectors** (the areas the walls close in, each with a
floor and a ceiling), and the **things** placed on it. Units are the
map's own: the player is 32 wide and 56 tall, and a door is usually 64
wide. x goes east and y north; heights go up.

## Layout

The file is UTF-8 text, a line a record. The first line is
`strata-map 1`, the format and its version. Blank lines, and lines
starting with `#`, are left out. A line is words between spaces; a word
with spaces is in double quotes, with `\"` for a quote and `\\` for a
backslash; a quote can open in the middle of a word, so a texture with
a space in its name is written `fm="MY WALL"`. Numbers are decimal,
written with up to three decimals.

The order is the map's details, then vertices, sectors, walls and
things. Vertices and sectors are numbered from 0 in the order they're
written, and walls name them by those numbers.

### The map's details

| Line | What |
|---|---|
| `title "<text>"` | The name shown on the automap and the tally |
| `music "<name>"` | A tune made by the engine (`@pulse`, `@drift`, `@siege`, `@depths`, `@victory`) or a file in `music/`, by its whole name with its ending (`theme.ogg`) ([content.md](../systems/content.md#music)) |
| `sky "<texture>"` | The texture seen where a ceiling is `SKY` |
| `next "<map>"` | The map the exit goes to; none ends the episode |
| `secretnext "<map>"` | The map a secret exit goes to |
| `par <seconds>` | The time shown on the tally to beat |
| `message "<text>"` | A message a terminal or a message special shows, numbered from 1 in the order written; `\|` starts a new line, `\|\|` a new paragraph |

### Vertices

`vertex <x> <y>`, each from -32768 to 32768: a map with a corner
further out is refused, since its wall grid would be too big to hold.

### Sectors

`sector floor=<z> ceiling=<z> floortex=<texture> ceiltex=<texture> light=<0-255>`,
then any of:

| Key | What |
|---|---|
| `lightfx=` | `flicker`, `strobe`, `strobe_slow` or `glow`; any other word is read as none |
| `damage=` | Health a second lost standing on its floor, without the hazard suit |
| `secret=1` | Entering it counts a secret found |
| `tag=` | The number specials name it by |
| `floorx=`, `floory=` | How far the floor's texture is moved east and north, in texels (map units), -4096 to 4096 |
| `ceilx=`, `ceily=` | The same for the ceiling |
| `scrollx=`, `scrolly=` | How fast the floor's texture moves east and north, in whole texels a second, -1024 to 1024: only drawn, unless `carry=1` |
| `carry=1` | The floor's scroll carries what stands on it, at the scroll's speed and way ([gameplay.md](../systems/gameplay.md#sectors)) |
| `tint=` | Its light's colour: `red`, `orange`, `yellow`, `green`, `cyan`, `blue` or `purple`; white when none. Any other word refuses the map |
| `fog=` | Its fog: `gray`, `white`, `green`, `red` or `blue`, hiding more of what's in it the further from the view, wholly at 1,024 units; none when not given. Any other word refuses the map |
| `water=` | The height of the water it's filled with, its surface: swum in up to there ([gameplay.md](../systems/gameplay.md#swimming)). No water when not given, or at or under its floor |
| `watertex=` | The surface's texture, `WATER` when not given |

A ceiling texture of `SKY` shows the map's sky. The offsets and scroll
are written only when not 0. A scroll is a whole number of texels a
second so that, after 4096 seconds, every texture (at most 4096 a side)
is back where it began, and the drawing can wrap its time there.

### Walls

`wall <v1> <v2> front=<sector>`, then any of:

| Key | What |
|---|---|
| `back=` | The sector on its other side; without one, the wall is solid |
| `flags=` | Any of `impassable`, `blockmonsters`, `blocksound`, `upperunpegged`, `lowerunpegged`, `secret` (shown as a solid wall on the automap), `hidden` (not on the automap), `translucent` (its middle texture drawn half see-through), `ladder` (climbed: [gameplay.md](../systems/gameplay.md#ladders)), joined with `,` |
| `special=` | What it does: an action, or one of the names from before `trigger=` ([Specials](#specials)); `none` for nothing |
| `trigger=` | What sets its special off ([Specials](#specials)) |
| `key=` | The keycard its special asks for: `red`, `blue`, `yellow` or `none` |
| `speed=` | How fast its special moves what it moves, in units a second (a scroll's texture, in texels a second), from 1 to 4096 |
| `wait=` | How long its special's door stays open, or lift down, in seconds, from 0.01 to 3600 |
| `to=` | Where its floor, ceiling or elevator special takes the plane: `lowest`, `highest` or `next` beside it, `ceiling` (a floor's own ceiling) or `floor` (a ceiling's own floor) ([gameplay.md](../systems/gameplay.md#where-floors-and-ceilings-go)) |
| `by=` | Or how far, in units from 1 to 4096, the way its action goes; for `stairs`, each step's height; for `push`, how far back the block slides (128 without it) |
| `monsters=` | `1`: monsters set its special off too, `0` (the same as none): only the player and the two kinds monsters always do |
| `tag=` | The sectors its special works on, by their tag |
| `break=` | An opening that breaks: the damage, 1 to 10,000, it takes first ([gameplay.md](../systems/gameplay.md#what-breaks)). On a solid wall it does nothing |
| `broken=` | The texture its middles become when it breaks; none when not given, so it's an opening then |
| `fu=`, `fm=`, `fl=` | The front side's upper, middle and lower textures |
| `bu=`, `bm=`, `bl=` | The back side's |
| `fx=`, `fy=`, `bx=`, `by=` | A side's texture offsets, in texels |

The front sector is on the left going from `v1` to `v2`. `-` is no
texture. A solid wall always has its front textures written; a side's
middle texture on an opening is drawn see-through, as bars or a grate.
The *upper* part is where the other side's ceiling is lower, the *lower*
where its floor is higher. *Unpegged* textures hang from the ceiling
(upper and lower parts) or stand on the floor (a solid wall, a grate)
instead, so a door's frame doesn't move with it.

A side's texture runs along its wall a texel a map unit: the front's
from `v1` to `v2`, the back's from `v2` to `v1`, its first column `fx`
(`bx`) texels into the texture. Its top row is where the part's texture
hangs, less `fy` (`by`), and it repeats both ways:

| Part | Where its texture's top row is | Unpegged |
|---|---|---|
| A solid wall | At the ceiling | Its height above the floor (lower unpegged) |
| Upper | Its height above the other side's ceiling | At the ceiling (upper unpegged) |
| Lower | At the other side's floor | At the ceiling (lower unpegged) |
| A grate | At the lower of the two ceilings | Its height above the higher of the two floors (lower unpegged) |
| A grate on a wall inside one sector | At the ceiling, or its height above the floor if that's lower | Not used |

So two walls meeting at a vertex show a texture without a seam when the
second's offset across is the first's plus the first's length, give or
take the texture's width; the editor's *Align across* sets them so
([editor.md](../systems/editor.md#lining-textures-up)).

### Specials

A wall's special is an action (`special=`), what sets it off
(`trigger=`) and the keycard it asks for (`key=`), in any combination:
`special=lift trigger=shoot_repeat key=blue` is a lift that comes down
each time the wall is shot, if the player has the blue keycard. What
each action does is in [gameplay.md](../systems/gameplay.md#specials).
Without `trigger=` a special has its action's own; without `key=` it asks
for none. The keys may come in any order on the line.

| `special=` | Its own trigger |
|---|---|
| `door`, `lift`, `lights_on`, `lights_off`, `message`, `elevator`, `travel` | `use_repeat` |
| `door_open`, `floor_raise`, `floor_lower`, `ceiling_raise`, `ceiling_lower`, `stairs`, `lift_endless`, `lift_stop`, `crusher_stop`, `exit`, `exit_secret`, `push` | `use_once` |
| `door_close`, `crusher` | `walk_once` |
| `teleport` | `walk_repeat` |
| `scroll` | `none` |

| `trigger=` | What sets it off |
|---|---|
| `walk_once`, `walk_repeat` | The player crossing the wall |
| `use_once`, `use_repeat` | The player using it |
| `shoot_once`, `shoot_repeat` | A shot of the player's hitting it, or a hit-scan shot (not a bolt or rocket) passing through it |
| `killed` | The last living monster with the wall's tag dying, once; its `key=` does nothing |
| `none` | Nothing: a scroll's, which scrolls from the start |

While the player lies dead, none goes off but a teleport or door a
monster sets off ([gameplay.md](../systems/gameplay.md#specials)). A
`_once` trigger is used up the first time its special does something;
a `_repeat` one stays. Without `speed=` or `wait=`, a special moves and
waits as its action does
([gameplay.md](../systems/gameplay.md#specials)); `speed=0`, `wait=0`
and values past their range are refused, as the least ones are the
least a map writes with three decimals. A `trigger=`, `key=`, `speed=`,
`wait=`, `to=`, `by=` or `monsters=` on a wall with no special is
refused, as is a name the engine doesn't have. So are `to=` and `by=`
on a special that moves no floor or ceiling, both on one wall, a
floor's `to=floor` and a ceiling's `to=ceiling`, and on `stairs` any
`to=`, on `elevator` `by=` or a `to=` other than `lowest` or `highest`.
`special=floor_lower trigger=walk_once to=next monsters=1` lowers the
tagged floors to the next floor below beside them when the player or a
monster walks over the wall.

Maps written before `trigger=` named a whole special at once. Those
names are read as they always were, and written the new way:

| Old name | Read as |
|---|---|
| `door`, `door_red`, `door_blue`, `door_yellow` | `door`, with `key=` the colour |
| `door_open_switch`, `door_open_red_switch`, `door_open_blue_switch`, `door_open_yellow_switch` | `door_open`, with `key=` the colour |
| `door_open_walk`, `door_open_shoot` | `door_open`, with `walk_once` or `shoot_once` |
| `door_close_walk` | `door_close` |
| `lift`, `lift_walk` | `lift`, with `use_repeat` or `walk_repeat` |
| `floor_raise_switch`, `floor_raise_walk` | `floor_raise`, with `use_once` or `walk_once` |
| `floor_lower_switch`, `floor_lower_walk` | `floor_lower`, with `use_once` or `walk_once` |
| `crusher_walk` | `crusher` |
| `lights_on_switch`, `lights_off_switch` | `lights_on`, `lights_off` |
| `lights_off_walk` | `lights_off`, with `walk_once` |
| `teleport` | `teleport` |
| `exit`, `exit_walk` | `exit`, with `use_once` or `walk_once` |
| `exit_secret` | `exit_secret` |
| `message`, `message_walk` | `message`, with `use_repeat` or `walk_once` |
| `scroll` | `scroll` |

A map is written with `special=` the action, `trigger=` only where it
isn't the action's own, and `key=`, `speed=` and `wait=` only where
there's one, so a plain door is still `special=door`. A Strata from before `trigger=` knows
only the old names, and skips `trigger=` and `key=` as keys it doesn't
know: a map written now may be refused there, or play otherwise.

### Things

`thing <type> <x> <y> angle=<degrees>`, then any of:

| Key | What |
|---|---|
| `flags=` | Any of `easy`, `medium`, `hard` (the skills it's on: [gameplay.md](../systems/gameplay.md#skills)) and `ambush` (a monster that waits to see the player, whatever it hears); without it, every skill |
| `tag=` | For a terminal, its message; for a teleport destination, the teleporters that go to it; for a monster, the walls with `trigger=killed` its death, with the others so tagged, sets off |

The types are the engine's ([things.md](things.md)); angles are 0 east,
90 north.

## Behaviour

A sector's walls don't have to be written together, nor its outline in
order: the engine finds which walls bound each sector by their `front=`
and `back=`. A sector may have holes (a pillar is a hole in a room's
floor), and may be more than one piece. Where a texture is named that
neither the engine nor the project has, the wall shows a checkerboard,
and the name is kept and written back as it was; the editor's checks
count it an error, as they do a sky that's no texture, a next map that
isn't in `maps/` and music that's nowhere
([editor.md](../systems/editor.md#checks)). A line or a key the
engine doesn't know is skipped, so that a map from a later version
still reads; a typo in a key's name is skipped the same way, without a
word. A map's script isn't in its `.smap`: it's a `.script` file of the
same name beside it, read with it ([script.md](script.md)).

### Prefabs

A prefab, in a project's `prefabs/` folder, is a map file holding a few
sectors to insert in maps: a crate, a pillar, a door with its frame
([editor.md](../systems/editor.md#prefabs)). It's written and read as a
map is, its `title` its name; its messages are those its terminals and
message walls show. Its places are where they were copied from, the
editor moving them to where it's inserted. One with no sectors, with a
sector no wall bounds, or with a thing further from 0 than a corner may
be (32768) is refused, as is one that doesn't read, naming the file and
what's wrong. The game doesn't read prefabs, and Verify Game Files and
the checks pass them by.

## In Reluva

`parseMap` and `writeMap` (`src/engines/strata/formats/map_file.cpp`) read
and write the text; `loadMap` and `saveMap` the files, a save going to a
new file first and then over the old one, so a failed save leaves the
map as it was. A map that doesn't read is refused with the line at
fault. The editor saves a map with errors too, as work in progress, and
says how many its checks found ([editor.md](../systems/editor.md#checks)). `reluva-tool strata check`
lists a project's problems and each map's, and `reluva-tool strata plan`
draws a map from above. `loadPrefab` reads a prefab, and
`Project::prefabs` lists them (`src/engines/strata/project.cpp`).

## Sources and checks

- **Where the facts come from:** Strata's own code; the format is its
  own, made for this engine. Where a side's texture is drawn is the
  renderer's (`src/engines/strata/render/renderer.cpp`).
- **How it was checked:** the `strata.unit.maps` tests write every demo
  map, read it back and write it the same again, and read broken maps;
  and line textures up by the rules for where they're drawn, which
  pictures from `reluva-tool strata render` showed without a seam
  ([TESTING.md](../TESTING.md#unit-tests)).

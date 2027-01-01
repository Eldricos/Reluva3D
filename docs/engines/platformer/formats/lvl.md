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
| `weather` | Rain, snow, leaves or dust drawn over the play, then its settings ([below](#effects)) | None |
| `dark` | How dark the level is where no light reaches, in percent, 0 to 100, then its settings ([below](#effects)) | `0`: not dark |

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

#### Effects

`weather` and `dark` are drawn alone: they change nothing of the play,
so a level plays the same, tick for tick, with them or without, and a
demo or a route through it with them. Options' Weather and Dark draws
them in full, the weather a quarter as thick and the dark half as deep,
or not at all ([front-end.md](../systems/front-end.md#options)).

`weather` is `none`, `rain`, `snow`, `leaves` or `dust`, then any of
these:

| Setting | Value | Default |
|---|---|---|
| `density` | How thick, in percent of the kind's own, 1 to 400 | `100` |
| `layer` | `front`: over everything; `back`: behind the tiles, so that it shows only in the open sky and behind the back plane's gaps | `front` |

Each kind is so many pieces to a square of 512 x 512 pixels at 100%:
rain 400, snow 240, leaves 40, dust 150. The square repeats across the
whole level, so the weather is carried with the level as the view moves.
Each piece's place, speed and look come from a hash of its number and
the level's file name (the number that seeds its play), and its place at
a tick is worked out afresh from them in whole numbers: where it began,
plus its speed in sixteenths of a pixel a tick times the ticks, plus a
sway from side to side over a while of its own (up and down for dust),
round the square. So it's the same each time the level is played, on
every system. Rain falls 6 to 8 pixels a tick, slanting right, a streak
of 4 pixels in light cyan; snow half a pixel to a pixel, swaying, in
white and grey, now and then 2 pixels across; leaves slowly, carried
right and swaying wide, in brown, yellow and light red; dust is blown
right 1.5 to 3 pixels a tick, in grey and brown. All are in the game's
sixteen colours.

`dark` is the percent each pixel is dimmed where nothing lights it, then
`light=` and how far the player's own light reaches, in pixels, 0 (none)
to 256, by default 64. A `weather` of `none` with settings, or a `dark`
of `0` with a `light=`, is written as such: the Level panel keeps them
while there's no weather or dark, for when there is again. A light is whole within half its reach, then in
three rings each a quarter darker, then as dark as the level is beyond
its reach, so it has the stepped edge of a game of few colours; where
lights meet, the brightest wins. Each pixel's red, green and blue are
multiplied by its brightness in 256ths, in whole numbers. What lights a
dark level:

- the player, at the middle of their body; with two playing together,
  each, but not one out of play till they're back;
- a `light` object, at its tile's middle, as far as its Reach, while
  it's on: one with a name a switch can turn off and on
  ([objects.md](../systems/objects.md#effects)); none whose `skill` is
  above the difficulty played (the editor shows every one);
- a moving platform with a Lamp, at the platform's middle wherever it
  has got to;
- each tile, of either plane, that tiles.ini gives a `light`
  ([tiles-ini.md](tiles-ini.md)): in the engine's own tiles, lava 40
  pixels, torches 56, lamps 48 and crystals 24.

A `darkness` object switched off lights the whole level, as if it had no
`dark`, until it's switched on again ([objects.md](../systems/objects.md#effects)).
The dark drawn is the world's as it is then, so a level whose darkness or
lights are switched still plays the same, tick for tick, with Effects on
or off.

At most 96 lights are drawn at once, the players' first, then the
objects' (the lights in their order, then the platforms' lamps), then
the tiles' row by row; those that can't reach the view
aren't counted. The score box, the boss's bar and the level's timer are
drawn over the dark, as they are over the play.

```ini
weather=snow density=60
dark=70 light=72
```

A kind, a setting or a value out of range that isn't one of these
refuses the file. The editor sets both in the Level panel and shows them
with the View panel's Weather, Dark ([editor.md](../systems/editor.md#seeing-the-level)).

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
ability 12 11 ability=swim text="You can swim now."
teleport 20 11 id=up target=down by=touch
teleport 52 4 id=down target=up by=touch
```

An object outside the level, or an area that doesn't fit in it, refuses
the file. The types and what each property does are in
[objects.md](../systems/objects.md); a property a type doesn't take is
kept, unused. Up to 20000 objects.

A game with health, weapons or boosts has their objects too
([objects.md](../systems/objects.md#health-weapons-and-boosts)): a
weapon by its name in game.ini, a boost by its own.

```ini
health 14 11 amount=2
health_up 40 6
weapon 22 11 weapon=scatter amount=8
boost 30 8 boost=jump seconds=15
```

In a game without what they're for they're read and kept, but not in
the level when it's played, and Check names them.

A game with items to carry ([objects.md](../systems/objects.md#items-to-carry))
has the `item` object, its item by its name in game.ini; a door or a
holder that asks for a card names it the same way. In a game without
items, an `item` object isn't in the level when it's played, and a door
asking for a card never opens; Check names both.

```ini
item 18 11 item=bomb amount=3
door 30 9 1 3 item=pass color=blue
```

A game whose game.ini's `objects` has them
([objects.md](../systems/objects.md#boxes-devices-and-letters)) has item
boxes, devices and bonus words with their letters. A box's line has its
own properties, then its pickup's, by the pickup's own names; a device
is an area; a letter names its word by the word's `id`. An enemy, a box
and a device can name a collection with `set`, as an item can, in any
game.

```ini
box 12 8 holds=points value=1000 open=head hits=2 target=door1
box 16 11 holds=weapon weapon=scatter amount=8 after=stays
device 24 9 3 2 hits=8 by=either touch=harms target=exit2 set=machines
word 1 1 id=word1 word=SKY bonus=10000 each=200 life=on
letter 30 6 word=word1 index=1
walker 40 11 set=machines
```

In a game without them, a box, a device, a word and a letter are read
and kept, but not in the level when it's played, and Check names them.

The scripted events ([objects.md](../systems/objects.md#scripted-events))
are likewise in a game whose `objects` names them: a trigger area, a
rising liquid, a crusher and an auto-scroll are areas; a spawner and a
screen shake are tiles, a spawner's on the tile it brings its enemies
to.

```ini
trigger 20 8 2 4 target=flood1
flood 18 4 12 8 id=flood1 liquid=lava speed=6
crusher 30 3 2 2 down=64 up=8 wait_top=40 wait_bottom=20
spawner 44 11 id=wave on=on kind=hopper count=6 every=120 most=2 target=door2
shake 1 1 id=quake ticks=60 strength=4
scroll 50 0 80 16 id=chase dir=right speed=12
```

In a game without them they're read and kept, but not in the level when
it's played, and Check names them.

Crates and ropes ([objects.md](../systems/objects.md#crates-and-ropes))
are tiles, in a game whose `objects` names them, as the scripted events
are: a crate stands on its tile's bottom, a rope hangs from the top of
its tile's middle.

```ini
crate 14 11
rope 22 3 length=6
```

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
  `platformer.unit.effects` writes and reads back the weather and the
  dark, each setting's ends, and refuses what isn't one; works out the
  weather's pieces at given ticks (the same as when it was written), its
  density, its motion and its repeating round the square; the dark's
  brightness at known distances from lights and where they meet; and
  draws a dark level the same as a lit one with Effects off, with its
  world unchanged by the drawing;
  the sample's levels are written, read and checked by the engine test;
  `platformer.unit.objectives` plays boxes, devices and words from such
  lines, and checks what Check says of them.

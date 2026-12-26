# Dark Forces: levels (`.lev`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/level.cpp` · **Checked on:** all 14 in the copy at hand (5,049 sectors, 38,511 walls) · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

A level's shape, as text: *sectors*, rooms seen from above, each a ring or
rings of walls with a floor and a ceiling. A wall may open on another
sector's. What stands in the level is in its [`.o`](o.md), what moves in its
[`.inf`](inf.md), and what has to be done in its [`.gol`](gol.md), all of the
same name.

Heights grow downwards: a ceiling's is less than its floor's.

## Layout

In `DARK.EXE`: `0x13880`. Lines come in one order, and the program stops at
one that isn't the next expected; only `MUSIC` may be left out. Blank lines
and those that start with `#` are passed over (`0x1e4d4`), and so is what
follows the last number a line needs. Capitals and small letters differ.

Numbers with a fraction are kept in 16 bits of whole and 16 of fraction,
and what doesn't fit is cut off, not rounded (`0x8eed8`).

### Head

| Line | What |
|---|---|
| `LEV 2.1` | The version, the only one taken |
| `LEVELNAME` name | |
| `PALETTE` file | [pal.md](pal.md) |
| `MUSIC` file | Not the level's music: most name one that no archive has, such as `AVENGE.GMD`, and each mission has its own by number ([music.md](../systems/music.md#tunes-and-moods)) *(from the code)* |
| `PARALLAX` x y | How many of the sky's pixels go by in a whole turn, across and up ([drawing.md](../systems/drawing.md#skies)) |
| `TEXTURES` n | At most how many follow |
| `TEXTURE:` file | One each, until a line that isn't one. `<NoTexture>` is none. One that can't be found is `default.bm` |
| `NUMSECTORS` n | How many sectors follow |

### Sector

| Line | What |
|---|---|
| `SECTOR` n | Its number |
| `NAME` name | For the level's script; nearly always empty |
| `AMBIENT` n | Its light, 0 to 31; 32, which is as bright, in a few |
| `FLOOR TEXTURE` t x y n | A texture, by its place in the list from 0, and how far it's moved; the last number is kept |
| `FLOOR ALTITUDE` y | |
| `CEILING TEXTURE` t x y n | As the floor's |
| `CEILING ALTITUDE` y | |
| `SECOND ALTITUDE` y | From the floor, down for the depth of water, or up for a walkway; 0 for neither *(published)* |
| `FLAGS` a b c | [Sector flags](#sector-flags) |
| `LAYER` n | Which of the map's layers it's on |
| `VERTICES` n | Then as many of `X:` x `Z:` z |
| `WALLS` n | Then as many walls |

The names `complete`, `boss` and `mohc` are looked for as the level is
read, and those sectors kept.

### Wall

One line, of these in this order:

| Part | What |
|---|---|
| `WALL LEFT:` a `RIGHT:` b | The vertices it goes between, by their place in the sector from 0 |
| `MID:` t x y n | The middle's texture (-1 for none) and how far it's moved; the last number is never used |
| `TOP:`, `BOT:` t x y n | Those over and under what it opens on, the same way |
| `SIGN:` t x y | A switch or a sign over the others |
| `ADJOIN:` s `MIRROR:` w | The sector it opens on, and which of that sector's walls faces it; both -1 for a solid wall |
| `WALK:` s | The same as `ADJOIN`; never used |
| `FLAGS:` a b c | [Wall flags](#wall-flags) |
| `LIGHT:` n | Added to the sector's; kept in 16 bits, so that the 65535 some have is -1 |

Moving a wall's texture by 1 moves it 8 of its pixels. A wall with an
`ADJOIN` and no `MIRROR` stops the program.

## Behaviour

How a level is drawn is in [drawing.md](../systems/drawing.md).

### Walls that face another

A wall's `MIRROR` should be the wall on the same line, opening back on its own
sector. In four levels some are not: five walls of `DTENTION`, four each of
`EXECUTOR` and `FUELSTAT`, and two of `TALAY` name one that opens on a third
sector. The program doesn't mind, and works out both walls' parts from the
first's two sectors (`0x5a834`).

### Sector flags

The first number's bits *(published)*, but for
those with an address or a link. `0x13880` also acts on three as it reads them (`0x2`,
`0x40` and `0x80000`):

| Bit | What |
|---|---|
| `0x1` | No ceiling: sky (`0x506a0`) |
| `0x2` | A door: a machine is made for it, with no script ([machinery.md](../systems/machinery.md#elevators)) |
| `0x4` | Shots bounce off its walls |
| `0x8` | The sky goes on into it from the next sector's (`0x54970`) |
| `0x10` | Ice ([moving.md](../systems/moving.md#walking)) |
| `0x20` | Snow, where a walk ends sooner (the same) |
| `0x40` | A wall that explodes when shot: a machine is made for it (`0x35178`) |
| `0x80` | No floor: a pit (`0x506a0`) |
| `0x100` | The pit goes on into it from the next sector's (`0x53d94`) |
| `0x200` | What moves in it crushes the player ([machinery.md](../systems/machinery.md#in-the-way)) |
| `0x400` | Its sky ends, and its pit starts, level with the camera, over its walls (`0x506a0`) |
| `0x800`, `0x1000` | It does a little harm, or much; both together, it's gas ([moving.md](../systems/moving.md#harm)) |
| `0x2000`, `0x4000` | Enemies never, or always, work its doors and lifts |
| `0x8000` | It never hides what stands in the sector it's seen from (`0x506a0`) |
| `0x10000` | One to start again in after dying ([moving.md](../systems/moving.md#dying)) |
| `0x20000`, `0x40000` | Set in play: it has been drawn; the player is in it |
| `0x80000` | A secret, counted for the level's total |

The second number is never used. The third is the light it gets when a
script changes the lights (`0x17eaf`).

### Wall flags

The first number's bits *(published, but for the first three, which the
pictures of the levels were checked with)*:

| Bit | What |
|---|---|
| `0x1` | The middle's texture is drawn though the wall opens on another sector (`0x53130`) |
| `0x2` | The sign shines |
| `0x4` | The texture is the other way round |
| `0x8` | A script may change its light |
| `0x10` | Its texture stays still as the sector moves |
| `0x20` | It moves with the sector |
| `0x40`, `0x80`, `0x100`, `0x200` | A script may scroll its top, middle, bottom or sign |
| `0x400` | Not on the map |
| `0x800`, `0x4000`, `0x8000` | On the map as a plain wall, a ledge or a door |
| `0x1000` | Its sign stays still as the sector moves |
| `0x2000` | It does harm |

The third number's *(published)*: `0x1`, the player climbs it whatever its
height; `0x2`, nobody gets through; `0x4`, enemies don't; `0x8`, shots
don't. Both sides of an opening have these four from either, once the level is
read (`0x1482e`).

## In Reluva

- `parseLevel` (`src/engines/jedi/formats/level.h`) reads one, and says at
  which line it can't. It also refuses a wall, a vertex, a sector or a
  texture that isn't there, which the program follows without looking.
- The data viewer's *Levels* page draws its map, all of it or by layers,
  with what its `.o` places.
- `loadScene` (`src/engines/jedi/world/scene.h`) builds from it what's drawn, and
  the viewer's *Views* page shows it from within.
- `reluva-tool jedi formats <install> lev` reads them all.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given (its MD5
  is in [REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#sources)); the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs), for
  what the flags mean.
- **How it was checked:** all 14 read to their ends, every wall that opens
  on another finding it; their maps looked at in the viewer; and
  `jedi.unit.texts`, on a level made in the test, whole, without each of
  its lines, and damaged. The levels are ones a fan has changed
  ([game-files.md](../systems/game-files.md#a-copy-with-changed-levels)).

## Open questions

- What the number after a floor's or ceiling's texture is for.
- What the flags without an address or a link do.

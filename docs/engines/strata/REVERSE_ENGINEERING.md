# Strata: how it was worked out

Nothing was worked out from another program: Strata is an engine of
Reluva's own, and its pages describe what its own code does. This page
says what it was made from and how it's checked, so it can be changed
with care.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from any game's code,
  nor from any engine's source, whatever its licence.
- **No game's code, text or assets are in it.** Its textures, sprites,
  sounds, music, maps and words are made by its own code or written for
  it; nothing is copied from, or drawn after, any game.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **General, published knowledge** of how such engines can work: a map
  of convex-or-not sectors drawn by casting through the openings between
  them, columns of walls with clipping windows, floors as horizontal
  spans, a palette with light-level tables, a fixed-rate world. These
  are textbook techniques, described in many places; none of Strata's
  code comes from any of them.
- **Reluva's own shared code**: the system layer, fonts, the mixer,
  MIDI and tracker playback, image reading, settings and the serializer
  (`src/common/`, `src/audio/`, `src/image/`).

## Methods

- **Pictures:** `reluva-tool strata render` and `reluva-tool strata tour`
  draw views to look at while changing the renderer, the content and the
  front end.
- **Maps:** `reluva-tool strata plan` draws a map from above and
  `reluva-tool strata check` lists its problems and its project's, as
  the editor's Checks does.
- **Rules:** the unit tests play the demo's maps tick by tick
  ([TESTING.md](TESTING.md#unit-tests)).

## The tools

`reluva-tool help strata` lists the engine's commands
(`src/engines/strata/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool strata new <folder> [empty]` | Makes a project: the demo, or one room to start from; not in a folder that has one |
| `reluva-tool strata check <project folder\|demo>` | Lists the project's problems and every map's; exits 1 if any map doesn't read or there's an error |
| `reluva-tool strata plan <project folder\|demo> <map> <out.png> [pixels a unit]` | Draws a map from above: walls, openings, specials and things, at 1/64 to 16 pixels a unit (0.5 unless given), no more than 8192 pixels each way |
| `reluva-tool strata render <project folder\|demo> <map> <out.png>` | Draws a map's view from its player start, or from a place given |
| `reluva-tool strata sprites <out.png> [scale]` | Draws every built-in sprite on one sheet, scaled 1 to 5 times (2 unless given) |
| `reluva-tool strata textures <out.png> [project folder\|demo]` | Draws every texture on one sheet, 8 across in cells of 128, each over its name: `*` after one that moves, `+` after a project's own; one larger than a cell (a sky) drawn smaller |
| `reluva-tool strata things [project folder\|demo]` | Prints every thing's and weapon's settings as a `things.ini` sets them, with the project's `things.ini` if one is given ([things.md](formats/things.md#listing-them)) |
| `reluva-tool strata tour <project folder> <out folder>` | Plays a project through its title, a map and the editor, without a window, and saves pictures |

## Working files not included

None: every picture the tools make can be made again from the demo.

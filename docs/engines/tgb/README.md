# The Torque Game Builder engine

Torque Game Builder is GarageGames' engine for 2D games, whose games are
scripts and pictures that one program plays. Reluva reimplements that
program natively, for a family of games; each game's pages are in
`games/`. Engine id `tgb`, in `src/engines/tgb/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [G.H.O.S.T. Hunters: The Haunting of Majesty Manor](games/majestymanor/README.md) | `majestymanor` | Aisle 5 Games, eGames, 2007 | Windows | English, one CD | Its rooms can be searched; no sound, and not played to its end yet |

Many other games were made with it. None has been looked at, and later
versions of Torque Game Builder may have other formats.

## Where it stands

It recognises its game, imports it from its CD and checks its files. It
reads them all, which [the data viewer](#the-data-viewer) shows, and runs
the game's scripts, their screens and its rooms. Sounds are still to come,
and it hasn't been played past its first day. The plan is in
[games/majestymanor/PLAN.md](games/majestymanor/PLAN.md).

## Using it

Each game's page says how to add it and play it:
[The Haunting of Majesty Manor](games/majestymanor/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its family of games |
| [games/](games/) | A folder per game, for what was worked out from it: [majestymanor](games/majestymanor/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `tgb.cpp` | The `MetaEngine` (what the launcher asks of the engine) and the `Engine` |
| `detection.cpp`, `.h` | Recognising the game, importing it, and Verify Game Files |
| `formats/` | Readers of the game's files: scripts, encrypted pictures, fonts, the particle effect, and rooms as their scripts write them |
| `script/` | TorqueScript: its compiler, the machine that runs it, its objects, and the program's functions for it |
| `program.cpp`, `.h` | A game running: its scripts, screen, keys and mouse |
| `interface/` | The canvas and the controls on it, and what draws them |
| `scene/` | Rooms: scenes, sprites, particles, and the window they show in |
| `sound.cpp`, `cipher.cpp` | The scripts' sounds, not heard yet, and the encryption of saves |
| `pages/` | The data viewer |
| `majestymanor/` | What's this game's alone: the list of its files |
| `metadata/` | The launcher's details of each game |
| `tools/` | `reluva-tool tgb` commands (`reluva-tool help tgb` lists them) |

## The data viewer

`reluva-viewer <game folder>` shows a game's data
([DEVELOPMENT.md](../../DEVELOPMENT.md#the-data-viewer)). Tab goes to the
next page, Left and Right to the next thing on it, Esc leaves.

| Page | What it shows | Its keys |
|---|---|---|
| Rooms | Each room, as its scripts lay it out | D: the flashlight's darkness. O: the outlines of what can be on the list |
| Pictures | Every picture, on grey squares where it's see-through | |
| Fonts | Every letter a font has, with its number | |
| Sounds | A sound's shape and length | Space: play, stop |
| Scripts | A script's code, or a particle effect, as text | Up, Down, Space: scroll |

## Tests

- `reluva-tests tgb` runs its unit tests and its engine test
  (`tests/engines/tgb/`).
- What they cover, and what to check by hand:
  [The Haunting of Majesty Manor's TESTING.md](games/majestymanor/TESTING.md).

## Terms

- **TorqueScript:** the language Torque's games are written in, compiled
  into `.dso` files.
- **Datablock:** an object that only describes something, such as a
  picture, for others to use by name.
- **Scene:** the sprites and effects of one place, and the camera that
  sees them.

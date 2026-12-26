# TerraGlyph: plan

## Goal

The English GSP CD of Scooby-Doo! Phantom of the Knight, imported from
the CD and played from its own files, as the original plays it, from its
logos to its ending.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, these pages, and a first
   look at the CD's files and the program.
2. **Detection and import** (done): `kVariants` keyed on `Scooby.exe`
   and `object.ini`; *Import Game...* from the CD, its image or an
   install with the CD ([systems/game-files.md](systems/game-files.md)).
3. **The program hosted** (done): `Scooby.exe` run in the x86
   interpreter, with Bink's own library loaded beside it and `cd/` as
   its CD drive ([systems/running.md](systems/running.md)): every
   function the two import stood in for; the engine's player (its
   thread, its frames shown, the pointer and input, pause, sound
   through the mixer); a run tool and a play tool, which can be played
   by hand as it runs; and the registry the program writes, kept
   between runs. It has been played through to its ending and credits
   at all three levels, and with each of the five culprits; a wrong
   accusation ends it too. Its sound is recorded, checked against the
   game's files, and sounds right. What's left open is listed on the
   page.
4. **The launcher's checklist** (done but for a controller): every item of
   [launcher-integration.md](../../launcher-integration.md#checklist)
   done or explained. Done: the game's details, its icon and name,
   Verify Game Files, Discs Needed, Game Controls, its controls' group,
   the reasons for Continue Game, Pause/Break and the frame cap, and the
   launcher's tests. Checked by hand in the launcher: the library's
   entry, the details, Verify Game Files, Game Controls, the game
   started, a click and a key, a click rebound to Space, F12
   screenshots, leaving the window, the play statistics, Backup and
   Restore, Locate Game, and an install without its CD (Discs Needed,
   then the CD added). Yet to be checked by hand: a controller, which
   the machine it was checked on hadn't.
5. **The formats**: the `.dat` files, the art file, `object.ini` and the
   strings, each with a page in `formats/`, for a data viewer
   (done: the readers, tools and pages, the data viewer's four pages,
   and a game-files test of them).

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-23 | A new engine, `terraglyph`, not a second game in `scoobydoo` | The program shares nothing with Jinx at the Sphinx's MMFW but the series; engines are named for what they rebuild, and this one names TerraGlyph as its maker |
| 2026-12-23 | The game's id is `phantom` | Short, like `jinx`, from the game's own name and its CD's marker file |
| 2026-12-23 | Hosted, as Jinx is | The program is a Win32 one on DirectDraw, DirectSound, DirectInput and Bink, all of which the x86 host has or can load |

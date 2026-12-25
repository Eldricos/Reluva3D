# The Jedi engine

LucasArts' first engine for first-person games, a DOS one, reimplemented
natively for a family of games: Star Wars: Dark Forces first. Engine id
`jedi`, in `src/engines/jedi/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: Dark Forces](games/darkforces/README.md) | `darkforces` | LucasArts, 1995 | DOS | English, 1.0 | Recognised, and its files checked; can't be played yet |

Outlaws (LucasArts, 1997, Windows) uses a later form of the engine
*(published)*. It would get a folder in `games/` once a copy has been
looked at. Jedi Knight, Dark Forces' sequel, runs on another engine,
[Sith](../sith/README.md).

## Where it stands

The launcher finds Dark Forces, shows its details and checks its files.
Starting it only says it can't be played yet. The way there, in phases, is
in [its plan](games/darkforces/PLAN.md).

## Using it

Each game's page says how to add it:
[Dark Forces](games/darkforces/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its family of games |
| [games/darkforces/](games/darkforces/README.md) | Dark Forces: its releases, plan, tests and how it was worked out |

What every game would share stays with Dark Forces' pages until a second
game is found to share it
([DOCUMENTATION_STANDARD.md](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)).

## Code

| Path | What |
|---|---|
| `jedi.cpp` | The `MetaEngine`, and the `Engine`, which can't play a game yet |
| `detection.cpp`, `detection.h` | The releases, telling them apart and checking their files |
| `metadata/` | The games' details in the launcher |
| `tools/` | `reluva-tool jedi` commands (`reluva-tool help jedi` lists them) |

## Tests

`reluva-tests jedi` runs its unit tests and its engine test
(`tests/engines/jedi/`), without a game's files. What they cover, and what
to check by hand: [Dark Forces' TESTING.md](games/darkforces/TESTING.md).

## Terms

- **Jedi:** the engine's name in `DARK.EXE`, whose error messages name its
  source files (`c:\proj\jedi\src\system\dosc.c`).
- **GOB:** the games' archives (`.GOB`), holding their data files. Jedi
  Knight's, of the same name, are laid out otherwise.

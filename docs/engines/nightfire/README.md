# The James Bond 007: Nightfire engine

The engine for one game, Gearbox Software's James Bond 007: Nightfire for
Windows. It is to run the game's own code, its engine and its two game
DLLs, in Reluva's x86 emulator, with Reluva itself in the place of the
game's SafeDisc-wrapped launcher, `Bond.exe`, which it never runs
([PLAN.md](PLAN.md)). Engine id `nightfire`, in `src/engines/nightfire/`.

## Games

Releases are recognised by the files in `kVariants`
(`src/engines/nightfire/nightfire.cpp`), made with `reluva --hash`.

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| James Bond 007: Nightfire | `nightfire` | Electronic Arts, 2002 | Windows | English 1.0 (`engine.dll`, the two game DLLs, `assets.007`); any other by its files' names, as an unknown release | Recognised and imported; not played yet |

## Where it stands

It recognises the game in the folder it was installed to, imports it
from there or from its two CDs, says how many of CD 2's movies a copy
lacks, checks its files and offers its readme. It reads the game's
archive, `bond/assets.007` ([formats/assets.md](formats/assets.md)),
with `bond/`'s loose files above it, as the game finds them: Verify
Game Files reads every file in it, and `reluva-tool` lists, extracts and
checks it. It doesn't run the game
yet: Run asks for the player's CD key, then shows an empty screen until
Escape. `reluva-tool nightfire
host` loads the game's modules in its emulator, in the launcher's
place, and starts its engine, which runs until it first calls the
renderer, which isn't there yet ([systems/hosting.md](systems/hosting.md)).
What comes next, and the decisions it rests on, are in [PLAN.md](PLAN.md).

## Using it

Import the game from its two CDs, each as a copy of its files or as an
`.iso` or cue sheet of it, without running its setup; or install it with
its own setup, then add the folder it was installed to (the one with
`Bond.exe`), or import it from there. What each file is, and what Reluva
does with it, is in [systems/game-files.md](systems/game-files.md).

- **CD 1** holds the game but the mission movies, in its `Nightfire/`
  folder. Import Game takes only that folder and the readme from it, so
  nothing else a copy of the disc may hold is copied.
- **CD 2's movies.** CD 2 holds only the 35 mission movies, in
  `Nightfire/bond/movies/`. An install without them is added all the
  same, and Missing Content, under Installation in its details, says how
  many are missing. Import Game copies the game with them: add CD 2 with
  *Add CD 2...*, or keep it in the folder the import starts from, beside
  CD 1 or the install. Of a copy of CD 2's files, its `Nightfire/`, or
  its `Nightfire/bond/` or `Nightfire/bond/movies/`, may be chosen too.
- **What the import leaves out:** of an install, SafeDisc's four files,
  the installer's uninstaller and its log (`UNWISE.EXE`, `INSTALL.LOG`),
  and `EA Support/` but for its `readme.txt`, which Manual and Documents
  offers as Readme; of CD 1, all but its `Nightfire/` and that readme.
- **Saves** from the original on Windows aren't in the install, and
  aren't imported: the game keeps them in the user's local application
  data ([systems/game-files.md](systems/game-files.md#where-the-game-writes)).
- **The CD key:** the game needs your own copy's CD key, single player
  too, as the original does. Enter it once in Game Settings, *CD Key*;
  Reluva keeps it in its settings, never shows it, and passes it to the
  game at every start. Without it, Run says so
  ([PLAN.md](PLAN.md#decisions)).
- **Not read:** images as `.mds` and `.mdf`, of either CD
  ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-supported)).

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases, and the decisions taken |
| [formats/](formats/) | A page per file format: [assets.md](formats/assets.md) (the game's archive, `assets.007`) |
| [systems/](systems/) | How the game behaves: [game-files.md](systems/game-files.md) (what the install and the two CDs hold, what Reluva needs and copies, and where the game writes), [hosting.md](systems/hosting.md) (the game's modules run in the launcher's place: what they expect of it, the memory layout, files, the registry and the network, and how far it gets) |
| [research/](research/README.md) | Working notes from the files and the plain modules' code: the modules and how the game starts, the archive, the maps, the other formats, the imports, the discs and the install |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original, and what it doesn't support |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `nightfire.cpp` | The `MetaEngine` (name, detection table, the library's details, making an `Engine`) and the `Engine` |
| `import.cpp` | Import Game: the install or CD 1, CD 2's movies, and what a copy without them lacks |
| `formats/` | Reading the game's files: its archive, `bond/assets.007` |
| `game_files.cpp` | The game's files as its engine finds them: `bond/`'s loose files over the archive's |
| `host/` | The game hosted in the x86 emulator: the memory layout, the registry's seeding, a network of none, and `GameHost`, which loads and starts the modules |
| `metadata/` | What the launcher says of the game, each fact with its source |
| `tools/` | `reluva-tool nightfire` commands (`reluva-tool help nightfire` lists them) |

## Tests

- `reluva-tests nightfire` runs its unit tests and its engine test
  (`tests/engines/nightfire/`).
- Its game-files test, on a retail install:
  `RELUVA_NIGHTFIRE=<the install> ctest -L gamedata -R nightfire` (see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests)).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **`Bond.exe`:** the game's launcher, wrapped by SafeDisc 2; Reluva
  never runs it ([systems/game-files.md](systems/game-files.md#the-install)).
- **`assets.007`:** the game's archive, in `bond/`, which holds most of
  its data ([formats/assets.md](formats/assets.md)).
- **The game folder:** `bond/`, beside the program's modules: the
  archive, the two game DLLs, the movies and the music.
- **The mission movies:** the 35 cut scenes of the missions, on CD 2 and
  in a full install's `bond/movies/`.

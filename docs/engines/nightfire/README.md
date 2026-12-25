# The James Bond 007: Nightfire engine

<!-- One or two sentences: what the engine runs, and whether it's meant for
one game or a family of games (then see docs/DOCUMENTATION_STANDARD.md,
for its games/ folders). -->
Engine id `nightfire`, in `src/engines/nightfire/`.

## Games

<!-- A row per game. Releases are recognised by the files in `kVariants`
(src/engines/nightfire/nightfire.cpp), made with `reluva --hash <files...>`. -->

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| James Bond 007: Nightfire | `nightfire` | Electronic Arts, 2002 | Windows | English 1.0 (`engine.dll`, the two game DLLs, `assets.007`); any other by its files' names, as an unknown release | Recognised and imported; not played yet |

## Where it stands

<!-- What works now, in a few lines, kept up to date. Plans, phases and
dated progress go in PLAN.md (docs/templates/plan.md), not here. -->
Started from the template: it recognises the game in the folder it was
installed to, imports it from there and CD 2, and shows an empty screen.

## Using it

<!-- What a player needs: which folder to add (or import from a CD), any
settings, the keys. On an engine for a family of games, where each game's
README says this, a line pointing to them. -->
Install the game with its own setup, then add the folder it was installed
to (the one with `Bond.exe`), or import it from there.

- **CD 2's movies.** CD 2 holds only the 35 mission movies, in
  `Nightfire/bond/movies/`. An install without them is added all the
  same, and Missing Content, under Installation in its details, says how
  many are missing. Import Game copies the install with them: add CD 2
  with *Add CD 2 or Installed Game...*, as a copy of its files or as an
  `.iso` or cue sheet of it, or keep it in the folder the import starts
  from, beside the install.
- **What the import leaves out:** SafeDisc's four files, the installer's
  uninstaller and its log (`UNWISE.EXE`, `INSTALL.LOG`), and `EA Support/`
  but for its `readme.txt`, which Manual and Documents offers as Readme.
- **Not read:** disc 1, and images as `.mds` and `.mdf`
  ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-supported)).

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| `formats/` | A page per file format, as it's worked out |
| `systems/` | A page per part of how the game behaves (scripts, dialogue, saves, AI...) |
| `research/` | Working notes: address maps, raw findings, notes on recordings |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

<!-- Link each folder once it has pages, and list its pages. The layout is
described in docs/DOCUMENTATION_STANDARD.md; page templates are in
docs/templates/. -->

## Code

<!-- Where things are in src/engines/nightfire/. Keep files by topic in
subfolders as it grows (the game's formats, its pages, its game logic). -->

| Path | What |
|---|---|
| `nightfire.cpp` | The `MetaEngine` (name, detection table, the library's details, making an `Engine`) and the `Engine` |
| `import.cpp` | Import Game: the install and CD 2's movies, and what an install without them lacks |
| `metadata/` | What the launcher says of the game, each fact with its source |
| `tools/` | `reluva-tool nightfire` commands (`reluva-tool help nightfire` lists them) |

## Tests

- `reluva-tests nightfire` runs its unit tests and its engine test
  (`tests/engines/nightfire/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

<!-- Words of the engine's own (its formats, its parts, the original's
names for them) that its pages use without explaining: a line each, in a
few words, with a link to the page that says more. Delete this section if
there are none. -->

- **<term>:** <what it is, in a few words>.

# The Game++ engine

<!-- One or two sentences: what the engine runs, and whether it's meant for
one game or a family of games (then see docs/DOCUMENTATION_STANDARD.md,
for its games/ folders). -->
Engine id `gamepp`, in `src/engines/gamepp/`.

## Games

<!-- A row per game. Releases are recognised by the files in `kVariants`
(src/engines/gamepp/gamepp.cpp), made with `reluva --hash <files...>`. -->

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| | | | | | Not yet recognised |

## Where it stands

<!-- What works now, in a few lines, kept up to date. Plans, phases and
dated progress go in PLAN.md (docs/templates/plan.md), not here. -->
Started from the template: it recognises nothing yet, and shows an empty
screen.

## Using it

<!-- What a player needs: which folder to add (or import from a CD), any
settings, the keys. On an engine for a family of games, where each game's
README says this, a line pointing to them. -->

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/](formats/) | A page per file format: [rpk.md](formats/rpk.md) (the archives), [code-bin.md](formats/code-bin.md) (the scripts) |
| [systems/](systems/) | How the game works: [game-files.md](systems/game-files.md) (its files, and telling releases apart), [scripts.md](systems/scripts.md) (what runs the game), [hosting.md](systems/hosting.md) (what running its own program takes) |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

<!-- Link each folder once it has pages, and list its pages. The layout is
described in docs/DOCUMENTATION_STANDARD.md; page templates are in
docs/templates/. -->

## Code

<!-- Where things are in src/engines/gamepp/. Keep files by topic in
subfolders as it grows (the game's formats, its pages, its game logic). -->

| Path | What |
|---|---|
| `gamepp.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool gamepp` commands (`reluva-tool help gamepp` lists them) |

## Tests

- `reluva-tests gamepp` runs its unit tests and its engine test
  (`tests/engines/gamepp/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

<!-- Words of the engine's own (its formats, its parts, the original's
names for them) that its pages use without explaining: a line each, in a
few words, with a link to the page that says more. Delete this section if
there are none. -->

- **<term>:** <what it is, in a few words>.

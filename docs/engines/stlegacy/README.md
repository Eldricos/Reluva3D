# The Star Trek: Legacy engine

For *Star Trek: Legacy* (Mad Doc Software, Bethesda Softworks, 2006), a
real-time strategy game of fleets in space, and for that one game: its
program is Mad Doc's own. Engine id `stlegacy`, in `src/engines/stlegacy/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Trek: Legacy | `stlegacy` | Bethesda Softworks, 2006 | Windows, one DVD | None yet: English 1.0, 1.1 and 1.2 to come | Not yet recognised |

The Xbox 360 version is another program, which this won't run.

## Where it stands

Started from the template: it recognises nothing yet, and shows an empty
screen. The first look at the game's files is done, and the plan made
from it ([PLAN.md](PLAN.md)): detection and import from the DVD come
next.

## Using it

Nothing yet: the game isn't recognised.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The goal, the phases and the decisions |
| [research/](research/README.md) | Working notes of the first look at the game's files: the program, the missions, the data, graphics, sound and movies, the disc and install, published sources |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

Pages in `formats/` and `systems/` come as the code that relies on them
is written.

## Code

| Path | What |
|---|---|
| `stlegacy.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool stlegacy` commands (`reluva-tool help stlegacy` lists them) |

## Tests

- `reluva-tests stlegacy` runs its unit tests and its engine test
  (`tests/engines/stlegacy/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Mad3D:** Mad Doc's 3D engine and its model files (`.m3d`)
  ([graphics.md](research/graphics.md#models)).
- **ODF:** an object definition, a text file of keys that defines a ship,
  weapon or other object; packed into `db.pak`
  ([data-files.md](research/data-files.md)).
- **DSL and DRL:** a mission's script (`*S.dsl`) and its rules
  (`*R.drl`), each a Windows DLL ([missions.md](research/missions.md)).
- **`ScriptInterface`:** the C++ object through which the mission DLLs
  call the game ([missions.md](research/missions.md)).
- **SOL:** a map file (`.sol`)
  ([missions.md](research/missions.md#maps)).

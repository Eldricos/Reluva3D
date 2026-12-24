# The StarCraft engine

It runs one game, Blizzard Entertainment's StarCraft. Engine id
`starcraft`, in `src/engines/starcraft/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| StarCraft | `starcraft` | Blizzard Entertainment, 1998 | Windows | English 1.05 | Recognised; not played yet |

A folder with other versions of `StarCraft.exe`, `storm.dll` and
`StarDat.mpq` is taken for an unknown release.

## Where it stands

It recognises the game's installed folder, and shows an empty screen when
started. Its archives, pictures, terrain, maps, tables and texts can be
read, with `reluva-tool starcraft`. What comes next is in [PLAN.md](PLAN.md).

## Using it

Add the folder the game is installed to, patched to 1.05. The CD will be
needed too, once the game is played, for its campaigns, movies and music.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [formats/](formats/) | The game's files: [what is where](formats/files.md), [pictures of units](formats/grp.md), [other pictures](formats/pcx.md), [terrain](formats/terrain.md), [maps](formats/chk.md), [tables](formats/dat.md), [texts](formats/tbl.md) |
| [systems/](systems/) | How it behaves: [its program, and what it needs](systems/program.md) |
| [PLAN.md](PLAN.md) | The plan and its decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `starcraft.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `formats/` | The readers of the game's files |
| `metadata/` | What the launcher says of the game |
| `tools/` | `reluva-tool starcraft` commands (`reluva-tool help starcraft` lists them) |

## Tests

- `reluva-tests starcraft` runs its unit tests and its engine test
  (`tests/engines/starcraft/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **MPQ:** Blizzard's archive format, which holds nearly all the game's
  data ([mpq.md](../../common/mpq.md)).
- **Tileset:** a kind of ground, such as jungle, and the tiles it's made of.
- **Storm:** `storm.dll`, Blizzard's own library under the game.
- **Provider:** a `.snp` file, a library for one way of connecting
  players.

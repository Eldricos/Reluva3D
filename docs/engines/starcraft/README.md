# The StarCraft engine

It runs one game, Blizzard Entertainment's StarCraft. Engine id
`starcraft`, in `src/engines/starcraft/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| StarCraft | `starcraft` | Blizzard Entertainment, 1998 | Windows | English 1.05 | Partial: one player, not played through |

A folder with other versions of `StarCraft.exe`, `storm.dll` and
`StarDat.mpq` is taken for an unknown release.

## Where it stands

The game's own program runs in the x86 emulator, from the launcher, with no
CD in a drive: movies, menus, campaigns, custom games, saved games, sound
and music. The first mission of each campaign was started, and won with the
game's own cheat; none has been played to its end by hand, and network games
haven't been tried.
What comes next is in [PLAN.md](PLAN.md).

## Using it

Use *Import Game* on the folder the game is installed to, patched to 1.05,
or on the folder that one is in. The game doesn't start without a file from
its CD: the import takes it from the CD's image (`.cue` or `.iso`) if that's
in one of those folders, or *Add CD...* from the CD, a copy or an image.

What the game writes (players, saved games and settings) is in the target's
save folder. `cdpath`, in `reluva.ini`, names a folder with the CD's
`INSTALL.EXE` to use in place of the import's `cd`.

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
| `folders.cpp` | Finding the CD's file, and the import |
| `host/` | The program run in the emulator, and its player: a thread that takes input and gives pictures |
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

# The StarCraft engine

It runs one game, Blizzard Entertainment's StarCraft, with its expansion,
Brood War, or without. Engine id `starcraft`, in `src/engines/starcraft/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| StarCraft | `starcraft` | Blizzard Entertainment, 1998 | Windows | English 1.05, and 1.00 as installed from the CD | Partial: not played through |
| StarCraft with Brood War | `starcraft` | Blizzard Entertainment, 1998 | Windows | English 1.05, and 1.04 as installed from the CD | Partial: not played through |

Brood War is installed over the game, and has one program for both, so an
install with it is one game in the launcher. A folder with other versions of
`StarCraft.exe`, `storm.dll` and `StarDat.mpq` is taken for an unknown
release, of Brood War if it has `BrooDat.mpq`.

## Where it stands

The game's own program runs in the x86 emulator, from the launcher, with no
CD in a drive: movies, menus, campaigns, custom games, saved games, sound
and music. Every mission of the campaigns, Brood War's three among
them, and of Enslavers starts, and the campaigns go on from one to the next when won with the game's own cheat;
none has been played to its end by hand. Players on the same network can
play each other.
What comes next is in [PLAN.md](PLAN.md).

## Using it

The game has to have been installed by its own installer, on Windows: it
doesn't start without what the installer makes from the CD key
([files.md](formats/files.md#the-players-own-data)). *Import Game* on the CD
alone says so, and *Add Installed Game...* adds the install.

Use *Import Game* on the folder the game is installed to, patched to 1.05 or
not, or on the folder that one is in. The game doesn't start without a file from
its CD: the import takes it from the CD's image (`.cue` or `.iso`) if that's
in one of those folders, or *Add CD...* from the CD, a copy or an image.

With Brood War, each CD has its own campaigns, movies and music. Brood War's
alone plays *Expansion*, and the original's alone *Original*; the import
takes either, says what the other is for, and *Add CD...* adds it. With both,
the game never asks for a CD.

What the game writes (players, saved games and settings) is in the target's
save folder. `cdpath`, in `reluva.ini`, names a folder with the CD's
`INSTALL.EXE` to use in place of the import's `cd`, and `broodwarcdpath` one
with Brood War's in place of `cdbroodwar`.

### More maps

Maps from elsewhere, such as ones made in the map editor on Windows, can be
added. The game reads its save folder over its own:

1. In the launcher, *More...*, then *Open Save Folder*.
2. Make a folder there named `maps`, if there's none, and copy the `.scm` and
   `.scx` files into it. They can be in folders of their own inside it.
3. In the game, *Play Custom*, or a network game: they're in the list with
   the rest. Names that don't start with a number in brackets are at its
   end.

The game folder's own `maps` works too, but goes when the game is imported
anew. Not every map suits a game of 1999:

- One made for a later version is refused, with *This scenario is intended
  for use with a StarCraft Expansion Set*, though Brood War is installed.
- One packed by zlib, as newer editors may do, closes the game as soon as
  it's chosen: 1.05's `storm.dll` can't unpack it. The map has to be saved
  without that, or taken out of the folder.

### Network games

Each player needs an installed copy of their own, of the same version, and
the computers have to be on the same network. Everyone picks *Multiplayer*,
*Local Area Network (IPX)*; one makes a game and the others join it from the
list. A firewall has to let Reluva take UDP on ports 6111 and 6112.

If a game isn't listed, put the other computers' names or addresses, with
commas between, in *Other Players' Computers* in the game's settings
(`networkaddress`). Across the Internet the computers need to share a
network, such as a VPN. *Network Play* (`network=off`) leaves it all out.
[network.md](systems/network.md) says how it works. The original game, or
another program that carries IPX, can't join.

### Controls and documents

*Game Controls* moves the game's keys, and has a controller's
([controls.md](systems/controls.md)). *Manual and Documents* opens its readme
and the map editor's help, which are Windows Help, as web pages.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [formats/](formats/) | The game's files: [what is where](formats/files.md), [pictures of units](formats/grp.md), [other pictures](formats/pcx.md), [terrain](formats/terrain.md), [maps](formats/chk.md), [tables](formats/dat.md), [texts](formats/tbl.md), [dialogs](formats/dialog.md), [animations](formats/iscript.md), [places on pictures](formats/overlay.md), [computer players](formats/aiscript.md), [triggers](formats/trigger.md), [kinds of custom game](formats/got.md), [fonts](formats/font.md) |
| [systems/](systems/) | How it behaves: [its program, and what it needs](systems/program.md), [its controls](systems/controls.md), [network games](systems/network.md) |
| [PLAN.md](PLAN.md) | The plan and its decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `starcraft.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `folders.cpp` | Finding the CDs' files, and the import |
| `host/` | The program run in the emulator, its player (a thread that takes input and gives pictures), and its controls |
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

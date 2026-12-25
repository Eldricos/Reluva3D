# Clue: Master Detective: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** one copy of the English release for DOS, from its
  floppies ([files.md](formats/files.md)). Addresses are `segment:offset` in
  its `EGACLUE.EXE`, unpacked, from the first byte.
- **The game running** in DOSBox 0.74-3, December 2026.
- **The game's credits**, its *About CLUE* box: Dalali Software programmed
  it, and Virgin Mastertronic holds its copyright, 1989.
- **Published:**
  [Wikipedia's page](https://en.wikipedia.org/wiki/Clue:_Master_Detective)
  on the game, for its publisher, its year and the computers it was for.

No source code of the game, and no other project's reading of it, was used.

## Methods

- **The programs** were unpacked by what their own unpacking code does, then
  disassembled from the entry and from every far call their relocations
  show. All the relocations are read with no byte left over.
- **The pictures** were worked out from the EGA and CGA files side by side,
  then compared pixel by pixel with the game's own screen
  ([pictures.md](formats/pictures.md#sources-and-checks)).
- **The text and the board** were found by the pointers the relocations show
  and by the board's shape, in all three programs, then drawn over the
  game's own board
  ([program-data.md](formats/program-data.md#sources-and-checks)).
- **The game's own functions** are called one at a time in an emulator,
  Unicorn, to compare a rewrite with them. Its random numbers were the first:
  5,000, none different from the rule written down. Then its dealing, and
  where a player may step
  ([playing.md](systems/playing.md#sources-and-checks)).
- **Whole games between computer players** run in the same emulator, with what
  draws, waits and makes sounds left out. Every alert is kept, with where
  everybody is and what each computer player knows. Compared with Reluva's, line
  by line, the first difference shows what was read wrongly
  ([computers.md](systems/computers.md#sources-and-checks)). That caught two
  mistakes: that they work things out before the game starts, and forget what
  they'd say of it.
- **The turns** were read from the code, by a script that turns each function
  into plain expressions, then played beside the game. For that, a copy of the
  unpacked program was changed to start its random numbers from a chosen
  number instead of the clock, so that DOSBox and Reluva deal the same.
- **DOSBox** was set to `machine=ega`, `core=normal` and `cycles=fixed 3000`,
  and driven by sent clicks and keys. Clicks sent before the set-up screen
  are lost. It takes the pointer to a part of its window, not to a pixel of
  the game's: over the 320 by 200 it was at 0.97 of the x sent, and 0.945 of the
  y, less a half.
- **The menus and the screens** were read from the code, then compared with
  the game's own screens, by sending both the same clicks
  ([interface.md](systems/interface.md#sources-and-checks)). That caught one
  mistake in reading the code: where a menu opens.

## The tools

`reluva-tool help cluemd` lists the engine's commands
(`src/engines/cluemd/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |
| `verify` | Checks a game folder, as *Verify Game Files* does |
| `pictures` | Reads every picture, the font, the pointers and the board's small pictures, and writes each kind as a PNG |
| `text` | Prints the text in `EGACLUE.EXE` |
| `board` | Prints the board in `EGACLUE.EXE` |
| `page` | Draws one of the data viewer's pages as a PNG |
| `play` | Plays the game without a window, a step at a time, and keeps its screens as PNGs |
| `deal` | Prints the original's deal, who begins and their throw, for a hundredth of a second it's started at |
| `game` | Plays a game between computer players, and prints all that's said, with where everybody is and a checksum of what they know |
| `saved` | Prints what a saved game holds, the original's or Reluva's, and whether Reluva would write the same |
| `printed` | Prints what *Print Note* or *Print Game* writes, for a saved game |
| `games` | Plays many of them, and counts who won and how long they took |

`reluva-tool dos-info` unpacks any of the three programs
([dos-programs.md](../../common/dos-programs.md)).

The research scripts are in
[tools/cluemd-re/](../../../tools/cluemd-re/README.md): the unpacker, the
disassembly, and the calls into the original.

## Working files not included

- **The unpacked programs and their disassembly:** the scripts make them
  again from your own copy.
- **Pictures of the game running.**

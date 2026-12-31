# StarCraft: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **Leaked source is never used,** and the projects that rebuild this
  program aren't read: [PLAN.md](PLAN.md#decisions).
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** an English install patched to 1.05, and the image
  of a US CD dated 11 March 1999.
- **The program:** `StarCraft.exe` (MD5
  `94fbbb84e729312a4e00300e74ed7b46`) and `storm.dll` (MD5
  `4181d56837585d1e4027073929975368`), disassembled with Capstone, and run
  in Reluva's x86 emulator.
- **Published:** "The MoPaQ File Format" by Justin Olbrantz, for the
  archives' layout; the Staredit Network's description of `scenario.chk`,
  in [StarCraft AI's copy](https://starcraftai.com/wiki/CHK_Format), for
  the maps'; ZSoft's of PCX.
- **A recording:** five public videos, 7 h 24 min in all, of a player's
  first time through the Terran campaign, in StarCraft: Remastered:
  "First time #Starcraft | #Campaign #Terran", missions 1 to 3, 4 to 6, 7,
  8-9 and 10. Only times and observations were taken from it.

## Methods

- The names of the archives' files were found from what the program, its
  tables and its texts mention, and by trying names like others.
- The sounds' packing was read in `storm.dll`. Then its own code was run
  alone, in the Unicorn emulator, on every packed sector of the archives
  and the maps, and its bytes compared with Reluva's.
- The layout of the tables was read from the lists the program loads them
  by, and the columns' meaning from their values, the texts and the maps.
- The lengths of the scripts' commands were found by running each one in
  the program's own code, in the Unicorn emulator, and watching which bytes
  it read; what they do, by reading that code. Every script was then
  followed to its end.
- The program was run with a script of keys and clicks, its screen saved
  as it went. Where it stopped, the code that
  refused was found from its last calls to Windows.

## The tools

`reluva-tool help starcraft` lists the engine's commands
(`src/engines/starcraft/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool starcraft files` | Lists a folder's files and their sizes |
| `reluva-tool starcraft play` | Plays the game with no window, from a script of keys and clicks, and saves its pictures and sound; `-set` gives it a setting, such as a binding |
| `reluva-tool starcraft check` | Reads every file in the archives, with a checksum of each |
| `reluva-tool starcraft check-play` | Plays the game along a set route, the same every time, for [the game-files test](TESTING.md#the-game-files-test) |
| `reluva-tool starcraft list` | Lists the archives' named files, or one archive's or map's |
| `reluva-tool starcraft extract` | Copies a file out of an archive |
| `reluva-tool starcraft picture` | Writes a `.pcx`, or a `.grp`'s frames, as a PNG |
| `reluva-tool starcraft terrain` | Writes a tileset's tiles as a PNG |
| `reluva-tool starcraft map` | Prints what a map is, and writes its ground and units as a PNG |
| `reluva-tool starcraft strings` | Prints a list of texts |
| `reluva-tool starcraft describe` | Prints what a dialog, a script, triggers, a `.lo?` or a `.got` says |
| `reluva-tool starcraft table` | Prints a table: units, weapons and the rest |

`-disc` and the CD's `INSTALL.EXE` after a command adds the CD's archive.

## Working files not included

- The extracted archives and the disassembly.

# SimAnt: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files,** 1.34 for Windows: its program, `SIMANTW.EXE`, a
  16-bit NE executable; and `SIMANTW.SYM`, the names of its routines, which
  its publisher left in the install. Addresses are given as segment and
  offset (`1:8562`), the segments numbered from 1 as in the file.
- **The game running** in Reluva, for what its menus and dialogs say.

## Methods

- The program needed no changes and no rewriting: what it calls of Windows
  was written, from Microsoft's documentation, until it ran
  ([win16.md](../../common/x86/win16.md)).
- Its keys come from its accelerator tables, its menus and the disassembly
  of its keyboard routines, each then pressed in the running game where its
  effect can be seen.
- A fault in a full game led to the order Windows hands out selectors in:
  the calls before it were listed, and the game's handler for a sound's end
  (2:8154) read.

## The tools

`reluva-tool help simant` lists the engine's commands
(`src/engines/simant/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |
| `play` | Plays the game from a script, and keeps pictures of it |

`reluva-tool ne-info` lists what the program imports, and its segments and
resources.

## Working files not included

The disassembly, made with Capstone from the program's segments.

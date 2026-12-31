# Battlegammon: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **Other players' code isn't copied.** ScummVM's Director engine and
  ProjectorRays may be read as a last resort, for a fact nothing else
  settles, which its page then marks *published*. Neither was opened for
  what is here.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the image of the English release's CD, a folder it
  was installed to, and the manual there.
- **`Xtras/Notify.x32`** (229,376 bytes, MD5
  `823cac8ceb357f27b63adbcb19f9fc0a`), disassembled. Addresses in these
  pages are in it, loaded at 0x10000000.
- **Published descriptions of Director's files:** Tonguetwister's format
  notes and Team Earthquake's documentation, both named in
  [movies.md](../../formats/movies.md#sources-and-checks). Their text was
  read, not the programs published beside them.

The original hasn't been seen running, and no recording of it was found.

## Methods

- **Director's files** were read with scripts of our own, each part to its
  last byte in all 15 files before it was written down: the map, the
  members, the pictures, the score's frames, the scripts' instructions.
- **Pictures** were checked by drawing six frames of the main movie: the
  menu, a board on each island in 2-D or 3-D, the setup page and the dice.
- **The scripts** were disassembled with the names that are in the files.
- **The library** was disassembled with `objdump` and split into functions
  by what is called. Its messages and the names of its commands say what
  many of them are for. The saved game on the CD gave the state's fields.

## The tools

`reluva-tool help director` lists the engine's commands
(`src/engines/director/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool director files <folder>` | lists every file, with its size |

## Working files not included

- The disassembly of `Notify.x32`:
  `objdump -d -M intel Notify.x32` on your own copy.
- The scripts that read Director's files. The pages in the engine's
  [formats/](../../formats/) say all they knew; phase 3 of the
  [plan](PLAN.md) puts it in commands of `reluva-tool`.

# Commander Keen 1: Marooned on Mars: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The game's files:** release 1.31 from a later CD of the five games.
- **The program,** `KEEN1.EXE`, unpacked by `reluva-tool unlzexe` and read for
  its text and the names of its files.
- **The original running** in DOSBox 0.74, left alone at its title, its
  memory read from outside.
- **Published write-ups** of the file formats and releases, named on the
  pages that use them. [PLAN.md](../../PLAN.md#sources) lists what is used
  and what is never read.

## Methods

- **The unpacker** was written from the one in the program itself,
  disassembled ([lzexe.md](../../../../common/lzexe.md#sources-and-checks)).
- **The file formats** as published were tried on every file with
  throwaway scripts, each file read to its end and compared with the sizes
  its own tables give.
- **The release** was told by the version the program states.

## The tools

`reluva-tool help keen` lists the engine's commands
(`src/engines/keen/tools/`). They work for every episode.

| Command | What it does |
|---|---|
| `reluva-tool keen files <folder> [game id]` | compares each game's files with the release Reluva knows |
| `reluva-tool keen verify <folder> <game id>` | what the launcher's Verify Game Files says |
| `reluva-tool import <folder> [destination] --game <game id>` | lists what would be imported, or imports it |
| `reluva-tool unlzexe <program> [output]` | unpacks the program, for a disassembler to read |

## Working files not included

- The unpacked program: `reluva-tool unlzexe` makes it from your copy.

# Paganitzu Part 1: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may
  not be used.

## Sources

- **The game's files:** 1.01 from a player's folder; 1.02 from the
  shareware's own packed file, `pagsw102.shr`, which was in the same
  player's Part 2 folder.
- **Its programs:** `paga1.exe`, `paga1.001` and `paga1.002`, unpacked.
- **The original running,** in DOSBox.
- **Published write-ups,** listed in [PLAN.md](../../PLAN.md#sources).

## Methods

- **The releases** were told apart by comparing the two copies byte by
  byte. `reluva --hash` prints what the detection table holds of a file.
- **`pagsw102.shr`** holds each file by name, packed by PKWARE's Data
  Compression Library, which `src/common/dcl.h` unpacks. All 16 numbered
  files and `PAGA1.EXE` came out whole: each but the programs, the rooms
  and the messages is the same as 1.01's.
- **The programs** are packed with LZEXE 0.91, and were unpacked by a
  script written from a published description of it.
- **What each number in a room is** was read by following the routine that
  draws a cell for every number, with a script that takes each comparison
  and jump as the program would. The same was done for the sounds.
- **Rooms were compared** by changing the room's number in a copy of a saved
  game, loading it in the original in DOSBox and beginning the room again.
  A script then compared the screenshots with `reluva-tool`'s pictures,
  cell by cell.

## The tools

`reluva-tool help paganitzu` lists the engine's commands
(`src/engines/paganitzu/tools/`):

| Command | What it does |
|---|---|
| `reluva-tool paganitzu files` | Reads every numbered file of a part: what it holds, and a checksum |
| `reluva-tool paganitzu room` | Draws a room, or a saved game's, and prints its numbers |
| `reluva-tool paganitzu picture` | Draws a file of tiles, or a library's picture |
| `reluva-tool paganitzu text` | Prints the messages, or draws one |
| `reluva-tool paganitzu screens` | Draws every room and message, with checksums |
| `reluva-tool paganitzu sounds` | Makes every sound, with checksums |

## Working files not included

- **The unpacked programs and their disassembly,** made from the player's
  own copy.
- **1.02's files,** unpacked from `pagsw102.shr` as described under
  [Methods](#methods).

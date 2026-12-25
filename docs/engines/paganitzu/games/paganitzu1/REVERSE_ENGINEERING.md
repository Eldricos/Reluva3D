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

- **The game's rules** were read from `paga1.002`, compiled BASIC. Its
  runtime's calls were named first, by what they do and the values they're
  given; a script then turned the code into statements a person can follow,
  with the variables named as their use became clear. The spiders' part was
  read again from its instructions, as the puzzles rest on it. The map of
  addresses is in [research/](../../research/README.md).
- **The rules were checked** by writing them again as a small model, in a
  script, and playing the same in both: the original's saved game after a
  few seconds has to be one the model passes through, word for word.
  [TESTING.md](TESTING.md#against-the-original) has what was
  tried. The one difference in a rule was found this way, in the codes: the
  program's numbers are 100 more than what's typed.
- **What it draws, and how fast,** was compared by films: DOSBox recorded the
  original's screen from a made-up saved game on, Reluva drew the same, and a
  script looked for each of one's pictures among the other's.
- **The title's program,** `paga1.001`, was read in the same way. The numbers of
  pcxLib's effects were matched to what they do by films.
- **A way through each room** was found by a search over Reluva's own rules,
  each room starting as the one before had left the game.
- **1.02's programs** were compared with 1.01's byte by byte, leaving out the
  addresses that DOS or the linker sets.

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
| `reluva-tool paganitzu play` | Plays the rules of Part 1 or 2 without a screen, from a room or a saved game, by keys for each half step, and saves |
| `reluva-tool paganitzu run` | Runs Part 1 or 2 whole, its menu too, by keys at given times, and takes pictures |

## Working files not included

- **The unpacked programs, their disassembly and their statements,** made
  from the player's own copy.
- **The scripts** that make them, the model of the rules, and the made-up
  saved games, which start from a player's own.
- **1.02's files,** unpacked from `pagsw102.shr` as described under
  [Methods](#methods).

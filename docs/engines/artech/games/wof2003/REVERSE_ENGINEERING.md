# Wheel of Fortune 2003: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** an English CD and an install made from it, with
  `Wheel3.exe` built 25 August 2002: what each file is, and the files
  to recognise it by, are in
  [research/first-survey.md](research/first-survey.md).
- **The executable,** `Wheel3.exe`: its PE headers and import table
  (`objdump -p`), the text in it (`strings`), and its disassembly
  (`reluva-tool pe-disasm`) for the archives' reader and the tables of names it
  holds.
- **The game's own `ReadMe.txt`,** for its rules (the $10,000 wedge, the
  Jackpot, the Bonus Question) and what it needs (DirectX 8.1,
  800 × 600 in 16-bit colour).
- **The original running:** recordings of it will be the checks for
  each phase, as they're made.
- **Published documentation:** Microsoft's for the Windows, DirectX,
  video codec (ICM) and audio codec (ACM) functions it calls; RFC 1950
  and 1951 for zlib; ETSI's GSM 06.10 for Vanna's voice.

## Methods

- **File layouts** are read from the files: headers and tables compared
  across the three `.dat` archives, and each finding checked on every
  entry of every file (each entry inflates to the size its table gives).
  Where the program's code reads a file, its disassembly is read too:
  the archives' opener gave the version check and the table's fields.
- **Sprites' colours** were found by drawing them over the backgrounds
  they belong to, in both byte orders, and keeping the one that fits.
- **What the program calls** is read from its import table, and
  compared with what `src/emulation/x86/` stands in for.
- **How it behaves** is found by running it in the x86 interpreter
  (`reluva-tool artech run`): the first function nothing stands in for
  stops it, by name, with the calls before it and where each returns
  to; the code at those addresses is then read to see what it wants.
  What's found is checked against recordings of the original.
- **The puzzle draw** was read in the disassembly (`0x41cd30`), then
  checked by counting the calls to `rand()` in a run, with when each was
  made and where it returned to (a local change to `run`'s tracing, not
  kept), and working each draw out from the seed: the puzzle on the board
  each time. A match's script is aimed at a puzzle the same way.
- **Where the wheel lands** was found the same way: the call to the
  wheel (`0x422940`) traced with its arguments, the position it was at
  and the one drawn for it, and the table of positions (`0x4a61d8`)
  dumped from a run, each round's wheel made from it. With the order of
  the calls known (a spin's, a letter's, the idle picks every few
  seconds), a spin is moved to a wedge by moving its click past one more
  call or one fewer, then checked by a run.

## The tools

`reluva-tool help artech` lists the engine's commands
(`src/engines/artech/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool artech files <game folder>` | Lists the files in a game folder, and their sizes |
| `reluva-tool artech dat-list <archive.dat>` | Lists a data archive's entries: type, sizes and offset |
| `reluva-tool artech dat-extract <archive.dat> <output folder> [entry]` | Writes an archive's entries to files: BMPs and WAVs as they are, sprites as PNGs, the rest as `.bin` |
| `reluva-tool artech puzzles <puzzle file>` | Lists a puzzle file's puzzles: category, solution and the Bonus Question's answers |
| `reluva-tool artech movies <Video folder> [output folder]` | Decodes every frame of every movie; with an output folder, writes their pictures as YUV 4:1:0, to compare with FFmpeg's (`ffmpeg -i <movie> -f rawvideo -pix_fmt yuv410p <file>`) |
| `reluva-tool artech run <game folder> <save folder> [-seconds N] [-frames <folder>] [-every <seconds>] [-from <seconds>] [-calls N] [-sound <file.wav>] [-click <seconds> <x> <y>]... [-key <seconds> <key>]... [-type <seconds> <text>]... [-fixed-clock <instructions a millisecond>]` | Runs `Wheel3.exe` in the x86 interpreter with no window: saves a frame a second, writes its sound, clicks, presses keys and types at the times given, on the host's clock or one that follows the instructions run (a run that repeats), then says what it ran, the last calls to stand-ins, and why it stopped |
| `reluva --hash <files...>` | Prints signatures for the detection table |
| `reluva-tool pe-disasm <file.exe> <address> [count]` | Disassembles the program from an address: the whole of it from 0x401000 for searching |
| `objdump -p <file>` | Lists a PE file's headers and the functions it imports |

## Working files not included

The game's files, entries taken out of its archives, and recordings of
the original are kept outside the repository. Every fact in the notes
can be found again from your own copy with the tools listed in
[The tools](#the-tools).

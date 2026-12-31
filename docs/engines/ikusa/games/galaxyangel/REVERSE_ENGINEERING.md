# Galaxy Angel: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** images of version 1.00's four CDs, whose MD5s are in
  [files.md](formats/files.md#sources-and-checks), and what the installer's
  cabinets hold. No install made by the game's own Setup has been seen.
- **The executables:** `GA.exe` and the engine's libraries, disassembled.
  The libraries export their classes by their C++ names, which these pages
  use. An address is in the file the page names, at the base address in
  [running.md](systems/running.md#the-programs-parts).
- **The program running** in Reluva's x86 emulator, not on a real PC. No
  recording of the original has been compared yet.
- **Published:** Microsoft's documentation of the Windows calls and of code
  page 932; RFC 1951; the
  [press](https://game.watch.impress.co.jp/docs/20020823/ga.htm) and
  [VNDB](https://vndb.org/v860) for the releases. No source code for the
  game, or for reading its files, was looked for or read.

## Methods

- **The installer:** its header read by the layout of
  [version 7's](../../../../common/installshield.md), and each file taken out
  compared with the MD5 the header has for it.
- **The archives and tables:** first compared side by side, then their
  readers in `IksBase.dll` read. Known only once every entry of every file
  could be read by the rules, and every checksum and hash was right.
- **The names:** the archives keep only a number for each. Names were
  gathered from the tables and scripts and their numbers looked up.
- **The scripts:** every line sorted by its shape and counted. A meaning
  taken from a pattern was tested on all of them: that the number before
  `->` is a script's name holds for all 1,238.
- **The program:** run by a small host written for it, which logged each
  file opened, each call missing and each character asked for, clicked at
  chosen frames and kept pictures. It was run twice, with the Japanese and
  the Western code page.

## The tools

`reluva-tool help ikusa` lists the engine's commands
(`src/engines/ikusa/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool ikusa files <folder>` | lists every file, with its size |

The scripts used for the above were short ones of our own, in Python, and
aren't kept: each page gives the rules they followed.

## Working files not included

- The disassembly of the program and the libraries: disassemble your own
  copy's, at the base addresses given.
- The entries of the archives: take them out by the rules in
  [archives.md](formats/archives.md).

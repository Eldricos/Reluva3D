# Star Trek: Starfleet Academy: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** images of the five CDs of the English 1.00 release
  (labels `SFACD_1` to `SFACD_5`), and an install made from them. Their
  hashes are in [research/first-survey.md](research/first-survey.md#the-discs).
- **The programs:** `sfa.exe` and `sfad3d.exe`, disassembled with
  binutils' `objdump`, and run in Reluva's
  [x86 emulator](../../common/x86/README.md).
- **Published write-ups,** for facts only: descriptions of Fallout's
  [`.DAT` archives](https://formats.kaitai.io/fallout_dat) and
  [scripts](https://fodev.net/files/fo2/int.html),
  [fonts](https://fodev.net/files/fo2/aaf.html) and
  [palettes](https://fodev.net/files/fo2/pal.html), and of
  [Interplay MVE](https://wiki.multimedia.cx/index.php/Interplay_MVE).

## Methods

A published layout is a starting point: it counts once a reader made from
it has read every one of this game's files.

What the program does is first seen in a scripted run
(`reluva-tool stacademy run`), with the files it opens (`-files`) and the
Windows functions it calls (`calls`), then found in its disassembly. A
later part of the story is reached by altering a copy of a saved game: it
holds the scripts' variables by name (`currentNode`, `nextSpaceMission`),
each number just before its name.

A decoder is checked by the program's own: the routine is called alone in
an emulator, on the game's files and on made-up ones that use what the
game's don't, and has to give the same bytes.

## The tools

`reluva-tool help stacademy` lists the engine's commands
(`src/engines/stacademy/tools/`): `check` reads every file of a game and
counts what's in them, `list` and `extract` find one, `show`, `sound` and
`film` decode one, and `page` draws the data viewer's pages.

## Working files not included

- The scratch archive reader the first survey was made with: the engine's
  own replaces it.
- A script that loads `sfa.exe` into the Unicorn emulator and calls its
  sound decoder (0x559990 to open, 0x559200 to decode) and its film's
  (0x56044d, 0x560489) on one file, to compare with Reluva's.

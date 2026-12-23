# The Crystal Key: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** version 1.1's two CDs and a folder it was
  installed to. The game's logic is there as text.
- **QuickTime 4.0.3,** on CD 1, disassembled for what the published
  descriptions of its formats leave out. `QuickTime.qts` is loaded at
  0x66800000; addresses in the docs are there.
- **Published write-ups** of QuickTime's formats, named on their pages.
- **FFmpeg,** run as a program to compare its output. Its source, and
  ScummVM's, weren't read.

The original hasn't been seen running.

## Methods

- **The movies:** every video frame and sound was decoded by Reluva and
  by FFmpeg, and their checksums compared.
- **QuickTime's installer** is an Installer VISE archive: raw deflate
  streams, each pair of bytes swapped. Its files were told by what they
  hold.
- **The CDs' `Setup.exe`** was taken apart by comparing its list with an
  installed folder ([setup-factory.md](../../../../common/setup-factory.md)).

## The tools

`reluva-tool help ishell` lists the engine's commands
(`src/engines/ishell/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool ishell files <folder>` | lists every file, with its size |
| `reluva-tool mov-frames <file> [folder]` | a movie's tracks; writes its frames and sounds |
| `reluva-tool picture <file> [out.tga]` | reads a picture; writes it as a TGA |

## Working files not included

- The disassembly of `QuickTime.qts`: unpack the installer's cache on CD
  1 as above, and disassemble the largest library.

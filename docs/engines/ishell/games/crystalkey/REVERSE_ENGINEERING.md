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
- **The runtime's libraries,** `Nutshell.dll` and `Plugins/`, for what
  each element, event and command does.
- **Published write-ups** of QuickTime's formats, named on their pages.
- **FFmpeg,** run as a program to compare its output. Its source, and
  ScummVM's, weren't read.

- **A recording of the original,** a playthrough streamed on YouTube, in
  37 parts of 1280 x 720 at 60 frames a second, on a computer of today. The
  game's picture is scaled by 1.5 up to part 9, and by 1.33 after it.

## Methods

- **The movies:** every video frame and sound was decoded by Reluva and
  by FFmpeg, and their checksums compared.
- **QuickTime's installer** is an Installer VISE archive: raw deflate
  streams, each pair of bytes swapped. Its files were told by what they
  hold.
- **The runtime's libraries** are written in the language of the
  documents, compiled for a small stack machine; each holds its classes,
  with their names, as a resource of type `KEY3`. A script of our own
  listed the methods as steps, from which the rules in
  [systems/](systems/) were taken. The parts in machine code (drawing,
  QuickTime) are called by number through a table in each library, and
  were disassembled where needed.
- **The CDs' `Setup.exe`** was taken apart by comparing its list with an
  installed folder ([setup-factory.md](../../../../common/setup-factory.md)).

- **The recording** was measured, frame by frame: a scene's own picture was
  fitted to the frame to find where the view looks, and the pointer was
  found by its shape. The menu, whose colours are known, showed that the
  recording keeps colours.

## The tools

`reluva-tool help ishell` lists the engine's commands
(`src/engines/ishell/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool ishell files <folder>` | lists every file, with its size |
| `reluva-tool ishell documents <folder> [folder]` | lists the archive's documents, and extracts them |
| `reluva-tool ishell document <folder> <name>` | prints a document as it's parsed |
| `reluva-tool ishell types <folder>` | parses every document, and counts the classes they use |
| `reluva-tool ishell media <folder> [-v]` | reads every film, picture, sound and scene |
| `reluva-tool ishell scene <file>` | lists a scene's nodes, or draws a view of one |
| `reluva-tool ishell play <folder> [moves] [saves]` | plays without a window, from a list of moves |
| `reluva-tool mov-frames <file> [folder]` | a movie's tracks; writes its frames and sounds |
| `reluva-tool picture <file> [out.tga]` | reads a picture; writes it as a TGA |

## Working files not included

- The disassembly of `QuickTime.qts`: unpack the installer's cache on CD
  1 as above, and disassemble the largest library.

# Streets of SimCity: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English retail CD of 1997, and an install
  made from it: [PLAN.md](PLAN.md#what-the-files-are) says what's on
  them.
- **The executable:** `Streets.exe` (3,400,192 bytes, MD5 of the whole
  file `df473d94fb4d6741628d58c251224c02`), so far only its PE headers,
  import table, strings and the class names its run-time type
  information keeps.
- **The readme** on the CD (`readme.txt`, "Last Minute Info: October
  21, 1997"): its command line options, and that the 3D engine is "a
  derivative of the SimCopter engine".
- **Published write-ups** of the SimCity 2000 city format, once the
  `.sc2` reader is written: as guides only, each fact checked against
  the CD's cities.

## Methods

- **The import table** (`objdump -p`) says which parts of Windows and
  DirectX the program calls, and so which stand-ins it needs.
- **Strings and class names** (`strings`): the file names the program
  opens and the names of its classes, which say how it's built; each
  string's address worked out from its place in the file and the
  program's section headers.
- **Listings of the CD and an install,** every file's MD5 compared, to
  find which files the installer copies and where
  ([systems/game-files.md](systems/game-files.md#the-install-and-the-cd)).

## The tools

`reluva-tool help sparkal` lists the engine's commands
(`src/engines/sparkal/tools/`).

<!-- A table: command, what it does. Research scripts that aren't part of
Reluva go in tools/sparkal-re/, with a README. -->

## Working files not included

<!-- What the notes mention but the repository leaves out (disassembly
dumps, extracted assets), and how to make each again from your own copy. -->

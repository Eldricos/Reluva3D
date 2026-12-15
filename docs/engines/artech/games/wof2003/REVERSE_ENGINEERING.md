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
  (`objdump -p`), and the text in it (`strings`).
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
- **What the program calls** is read from its import table, and
  compared with what `src/emulation/x86/` stands in for.
- **How it behaves** will be found by running it in the x86 interpreter
  and logging its calls, then checked against recordings of the
  original.

## The tools

`reluva-tool help artech` lists the engine's commands
(`src/engines/artech/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool artech files <game folder>` | Lists the files in a game folder, and their sizes |
| `reluva --hash <files...>` | Prints signatures for the detection table |
| `objdump -p <file>` | Lists a PE file's headers and the functions it imports |

## Working files not included

The game's files, entries taken out of its archives, and recordings of
the original are kept outside the repository. Every fact in the notes
can be found again from your own copy with the tools listed in
[The tools](#the-tools).

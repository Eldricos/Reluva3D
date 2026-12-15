# Battleship: Surface Thunder: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English 1.0 CD (`README.TXT` dated 31
  August 2000) and an install made from it by the game's own setup.
- **The executable:** `Battleship2.exe` (622,592 bytes), its headers,
  import table, strings and the interface GUIDs it holds, which give the
  DirectX interfaces it asks for.
- **The readme** (`ReadMe.txt`, on the CD and in the install): the
  controls, the command line's `-novideo`, the render modes, and what
  changed from the manual.
- **Microsoft's DirectX 6 and 7 documentation**, for the interfaces the
  program is given.

## Methods

- **The executable's tables** read with a PE reader (Python's `pefile`):
  which DLLs and functions the game calls, and so which stand-ins it
  needs.
- **File layouts** worked out from the files themselves, with short
  scripts reading every file of a kind side by side; a reader is then
  written in Reluva and run over every file.

## The tools

`reluva-tool help surfacethunder` lists the engine's commands
(`src/engines/surfacethunder/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool surfacethunder files <game folder>` | Every file in a game's folder, with its size |
| `reluva-tool surfacethunder mgf-list <file.mgf> [name filter]` | An MGF archive's files ([mgf.md](formats/mgf.md)) |
| `reluva-tool surfacethunder mgf-extract <file.mgf> <output dir> [name filter]` | An MGF archive's files, written to a folder |
| `reluva-tool surfacethunder run <game folder> [options]` | The game's program run in the x86 interpreter, to see how far it gets, with frames saved and input given at set frames ([running.md](systems/running.md#the-run-command)) |
| `reluva-tool import <CD or install> <dest>` | The game imported as *Import Game...* does ([game-files.md](systems/game-files.md)) |

## Working files not included

None yet.

# The Mystery of the Mummy: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **Other reimplementations' code isn't read.** ScummVM's PhoenixVR
  engine, OpenFVR and FFmpeg's 4X Movie decoder are other projects'
  reconstructions; only their written descriptions (wiki pages, format
  notes) may be read, as published sources, each fact checked against
  the game's files ([PLAN.md](PLAN.md#decisions)).
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The game's files:** the English Windows CD, and a folder installed
  from it.
- **The executable:** `game.exe` (622,592 bytes, linked 13 November
  2002), its imports, strings and code.

## Methods

- **The files:** compared with each other (chunk names, sizes, values that
  repeat), and read to their end by Reluva's readers.
- **The executable:** its import table and strings read with a PE dump.

## The tools

`reluva-tool help phoenixvr` lists the engine's commands
(`src/engines/phoenixvr/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool phoenixvr files <folder>` | Lists a game folder's files |
| `reluva-tool phoenixvr script <script.lst>` | Prints a script as it's read |
| `reluva-tool phoenixvr script-check <folder>` | Reads every script in a folder, looks for each warp's files, counts the commands |
| `reluva-tool phoenixvr hotspots <file.tst>` | Prints a warp's hot spots in degrees |

## Working files not included

None yet.

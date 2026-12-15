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
- **The executable:** its import table and strings read with a PE dump
  (`reluva-tool pe-info`); its code disassembled with GNU `objdump -d`
  and read by hand, starting from where it compares a chunk's tag with
  `STWP` and `STPC`. Constants were recognised by their values (JPEG's
  tables, the AAN IDCT's multipliers, JFIF's colour coefficients) and
  the data the code builds at run time worked out from the code. What was
  read, by address, is in [research/game-exe.md](research/game-exe.md).
- **Running the game's code:** where the code was too long to read for
  every case (the movies' predicted frames, unrolled for every block
  size), the game's own functions were run under the Unicorn emulator on
  the game's data, and their output taken as the answer
  ([tools/phoenixvr-re/](../../../../../tools/phoenixvr-re/README.md)).
  The predicted frames' decoder isn't in the code section: the game copies
  it from its data and patches it at load, so the copy was patched the
  same way and disassembled with `objdump -b binary`.
- **Checking a decoder:** a prototype written from the notes, then
  Reluva's own, run on every file and its output looked at; for the
  movies, compared with the game's own code's output, every frame and
  sample.

## The tools

`reluva-tool help phoenixvr` lists the engine's commands
(`src/engines/phoenixvr/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool phoenixvr files <folder>` | Lists a game folder's files |
| `reluva-tool phoenixvr script <script.lst>` | Prints a script as it's read |
| `reluva-tool phoenixvr script-check <folder>` | Reads every script in a folder, looks for each warp's files, counts the commands |
| `reluva-tool phoenixvr hotspots <file.tst>` | Prints a warp's hot spots in degrees |
| `reluva-tool phoenixvr vr-info <file.vr>` | Says what a picture holds |
| `reluva-tool phoenixvr vr-decode <file.vr> <dir> [animation]` | Writes a picture and an animation's frames as PNG files |
| `reluva-tool phoenixvr vr-check <folder>` | Decodes every picture and frame in a folder |
| `reluva-tool phoenixvr 4xm-info <file.4xm>` | Says what a movie is: its size, frames and sound |
| `reluva-tool phoenixvr 4xm-decode <file.4xm> <dir or .raw> [step]` | Writes a movie's frames as PNG files, or all of them as 5-6-5 pixels to compare |
| `reluva-tool phoenixvr 4xm-sound <file.4xm> <out.wav>` | Writes a movie's sound as a WAV file |
| `reluva-tool phoenixvr 4xm-check <folder>` | Decodes every movie in a folder |
| `tools/phoenixvr-re/` | Runs `game.exe`'s own movie decoders under Unicorn, to compare ([its README](../../../../../tools/phoenixvr-re/README.md)) |

## Working files not included

- **`game.exe`'s disassembly:** `objdump -d -M intel game.exe` from your
  own copy; addresses as loaded (base `0x400000`).

# TerraGlyph: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English GSP CD, and an install with The
  Learning Company's launcher, both from the player's own copy.
- **`Scooby.exe`**, from that CD: its imports, version block and strings,
  and its code, disassembled.

## Methods

- **The program:** a linear disassembly of its code sections, with each
  import and string it names marked, made with the Capstone
  disassembler; the code that uses a file's name was followed from the
  name to the calls that open it.
- **The files:** their sizes and first bytes, compared across the CD and
  the install.

## The tools

`reluva-tool help terraglyph` lists the engine's commands
(`src/engines/terraglyph/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists every file in a game's folder, with its size |
| `run` | Runs `Scooby.exe` and Bink's library in the x86 interpreter: what nothing stands in for, the stand-ins called, the files opened, frames written, keys and clicks at given frames, the registers at given addresses ([systems/running.md](systems/running.md#running-it-by-hand)) |
| `page` | Draws one of the data viewer's pages after given keys, as a PNG |
| `art-list` | Lists the art file's rooms and objects, with their blocks and names ([formats/art.md](formats/art.md#in-reluva)) |
| `art-room` | Writes a room's background as a PNG, and lists the objects it places |
| `art-object` | Writes an object's frames as PNGs, and lists its animations' steps |
| `art-check` | Draws every background and frame in the art file, and says which it can't |
| `eng-strings` | Lists a language file's messages ([formats/strings.md](formats/strings.md#in-reluva)) |
| `ini-objects` | Lists `object.ini`'s objects, and with the art file the names it doesn't have ([formats/objects.md](formats/objects.md#in-reluva)) |
| `dat-list` | Lists a sound file's sounds with their headers ([formats/sounds.md](formats/sounds.md#in-reluva)) |
| `dat-sound` | Writes a sound as a WAVE file, as written or as the game plays it, and lists its lips ([formats/sounds.md](formats/sounds.md#in-reluva)) |
| `play` | Plays the game as the engine does, with no window, in real time: clicks and keys at given seconds, a frame a second written ([systems/running.md](systems/running.md#running-it-by-hand)) |

## Working files not included

- **The disassembly of `Scooby.exe`**: from your own copy, with any
  disassembler that names imports, at its image base of 0x400000.

# Game++: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, scripts, text and assets stay in the player's copy.**
  Nothing of them is in this repository. The scripts keep their
  developers' comments, which are the game's too: they may be read, and
  aren't quoted.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** both CDs of the US retail release, 1.0, and an
  install made from them.
- **The executable:** that release's `focom.exe`, for its imports, its
  text, its class names and the commands it registers.
- **Published write-ups:** MultimediaWiki's pages on SMUSH and VIMA, for
  what the cut scenes and music are.
- **Not used:** any other program's source. The original has been seen
  running only in Reluva's emulator.

## Methods

- **The CDs** were read as ISO 9660 images from their raw sectors, and
  compared with the install file by file.
- **The archives and scripts** were worked out from their bytes, with
  scripts that read every one to its end and stop at what doesn't fit.
  What the archives' last bytes are came from the code that writes them,
  found from the mark's address.
- **The commands** were listed as the program registers them, running in
  the emulator, by the entries of its classes' tables they go through
  ([systems/hosting.md](systems/hosting.md#the-script-commands-told-of)).
  The classes were found by the names the compiler left in the program.

## The tools

`reluva-tool help gamepp` lists the engine's commands
(`src/engines/gamepp/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool gamepp files` | Lists every file in a game's folder, with its size |
| `reluva-tool gamepp rpk` | An archive's directory; `-check` reads every file in it |
| `reluva-tool gamepp extract` | Takes files out of an archive, all or those matching a pattern |
| `reluva-tool gamepp import` | What *Import Game...* copies from the CDs, their images or an install; `-to` copies it |
| `reluva-tool gamepp host` | Runs the retail program in the emulator, played by a script; `-commands` logs what its scripts call, by name |
| `reluva-tool media-needs` | The libraries the program and its DLLs need, and what of them Reluva lacks |
| `reluva-tool pe-info`, `pe-disasm` | What the program imports, and its instructions from an address |

## Working files not included

The extracted archives, the lists of the program's text and commands, and
the logs of what its scripts call.
Each is made again from your own copy by the methods above.

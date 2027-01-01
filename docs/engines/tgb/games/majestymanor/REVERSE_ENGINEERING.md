# The Haunting of Majesty Manor: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **The source of Torque Game Builder and the Torque Game Engine isn't
  read,** nor anything made from it: it was sold under a licence, and the
  copies online have none.
- **Nothing is taken from what's remembered of it.** Torque's source has
  been passed around for years, and an AI tool may have seen it. Each fact
  needs a source of its own before its code is written: an address in the
  program, a file, or a script of ours run in the original. Names for the
  program's parts are our own, but for those the game's files hold.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may
  not be used.

## Sources

- **The game's files:** the CD's image, and a folder the game was
  installed to ([setup.md](formats/setup.md)).
- **`GHOST Hunters.exe`,** 3,207,168 bytes, disassembled. It's loaded at
  0x400000; addresses in the docs are there.
- **The original running,** under Wine 9 on Linux with no graphics card
  and no sound.
- **A recording of the original,** a whole playthrough on YouTube
  (`9n0ykx4lWjE`): 2 hours and 50 minutes, 1280 x 720 at 25 frames a
  second, with sound. The game's picture is scaled by 0.94.
- **Published standards:** AES and SHA-256 (NIST), PNG and zlib, and the
  *Vorbis I specification* (Xiph.Org).
- **7-Zip, FFmpeg, Wine, Pillow and Xiph's `oggdec`,** run as programs. Their
  source wasn't read.

## Methods

- **The files** were compared with each other, and a layout kept only once
  a script of ours read every file of its kind to the last byte.
- **The interpreter** was found by its table of 80 operations (0x427de1),
  and each operation read from its own code.
- **The original was asked.** Its top `main.cs` is text: in a copy of the
  game's folder, a `main.cs` of our own runs any script and logs its
  answers in `console.log`. What the code was read to do was tried this
  way. It also logs its own classes and functions, with their arguments
  (181 classes).
- **The compiler was asked too.** It writes what it makes of a text script
  to a `.dso`. Hundreds of scripts, each for one thing, gave its rules;
  then random ones, compiled in both, showed what was missed. The machine
  was done the same way, by its log.
- **The screen was asked** with pages of controls of our own, shown one
  after another in the original by such a `main.cs` and photographed, and
  shown again in Reluva by `reluva-tool tgb play`. Each pixel was compared.
  Themes with a colour for each part showed what goes where. The mouse and
  keys were `xdotool`'s, and what the scripts were told was compared by
  the logs.
- **Rooms were asked** in the same way: the game's own 19, and scenes of
  ours. Each sprite was made to log being clicked, and `xdotool` clicked
  on all of them. The original crashes if a scene is deleted while the
  pointer is on its sprites, so each stayed until the end.
- **Sounds were asked** with an `OpenAL32.dll` of ours in the place of the
  game's. It plays nothing, and writes down each call with its numbers.
- **The recording's sounds** were found by comparing it with each of the
  game's files at every moment, which gives when each plays and how loud.
- **The whole game was asked:** a script added to the game's own played it
  in both programs, with the same seed for each day, and logged what each
  screen said. The original took about 20 minutes for it.

## The tools

`reluva-tool help tgb` lists the engine's commands
(`src/engines/tgb/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool tgb files <folder>` | lists every file, with its size |
| `reluva-tool tgb release <folder>` | makes the list of a release's files that `majestymanor/files.cpp` holds |
| `reluva-tool tgb check <folder> [-v]` | reads every file and room, and names each that's wrong |
| `reluva-tool tgb script <file.dso or .cs>` | prints a script's code, compiling it if it's text |
| `reluva-tool tgb run <folder> <script> [milliseconds] [folder to write to]` | runs a script, and prints its log |
| `reluva-tool tgb uses <folder> [folder in it]` | lists what the scripts use of the program |
| `reluva-tool tgb picture <folder> <picture> <out.png>` | writes an encrypted picture as a plain one |
| `reluva-tool tgb effect <file.eff>` | prints a particle effect |
| `reluva-viewer <folder>` | shows the game's data ([its pages](../../README.md#the-data-viewer)) |
| `reluva-tool nsis <setup.exe> [folder]` | lists or unpacks the CD's installer |
| `reluva-tool tgb play <folder> <steps> <folder for pictures> [folder to write to]` | plays the game by a list of steps, such as clicks, and keeps pictures of its screen |

## Working files not included

- **The disassembly** of `GHOST Hunters.exe`: any disassembler makes it.
- **The installer's files:** 7-Zip unpacks `setup.exe`.
- **The research scripts** that first read the files. Reluva's own readers
  have taken their place.

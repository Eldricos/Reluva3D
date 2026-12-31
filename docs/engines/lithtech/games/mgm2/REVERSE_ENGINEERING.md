# Mini Golf Master 2: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **No LithTech source code is read.** Copies of several LithTech games'
  source are public. We haven't established that any may be used, so none
  is opened, and no name is taken from one.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the eGames CD's image and a folder installed from
  it ([files.md](formats/files.md)).
- **The game's programs,** disassembled for what the files don't tell.
  Addresses are at each program's preferred base: `client.exe` at
  0x1ca0000, `MiniGolf.exe` at 0x400000, the libraries at 0x10000000.
- **The game's programs running** in the x86 emulator.
- **The game's readme, help and instructions,** which come with it.
- **MobyGames,** for who made and sold it, linked where it's used.

The original hasn't been seen running on Windows.

## Methods

- **The archive and the worlds** were read by scripts that stop at the
  first thing they can't account for, over every file
  ([rez.md](formats/rez.md#sources-and-checks),
  [dat.md](formats/dat.md#sources-and-checks)).
- **The worlds' geometry** came from the counts at each part's start: what
  each table had to be for the next to start where it must, over all 163.
  The lightmaps' places were settled by the points that had to fall inside
  them, and the rest by drawing it ([dat.md](formats/dat.md#sources-and-checks)).
- **The models** were read so too, with the loader in `client.exe` for what
  the files left open ([abc.md](formats/abc.md#sources-and-checks)).
- **The installer** was compared with the installed folder, file by file.
- **What the programs need of Windows** was found by running `client.exe`
  and adding what it stopped for
  ([running.md](systems/running.md#what-it-needs-of-the-emulator)).

## The tools

`reluva-tool help lithtech` lists the engine's commands
(`src/engines/lithtech/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool lithtech files <folder>` | lists every file, with its size |
| `reluva-tool lithtech play <folder>` | plays the game with no window, its input and pictures by frame number or from a file of commands, its calls listed on request |
| `reluva-tool lithtech textures <archive>`, and `pictures`, `sprites`, `fonts`, `courses`, `models`, `worlds` | reads every file of that kind, and says which it can't |
| `reluva-tool media-needs <folder>` | lists what a game's programs ask of the graphics and sound libraries |

## Working files not included

- The files out of `MINIGOLF.REZ`: read it as [rez.md](formats/rez.md)
  says.
- The scripts that played the course for two, and the build of `play` that
  set a putt's speed and traced a frame. [running.md](systems/running.md)
  says what they found.

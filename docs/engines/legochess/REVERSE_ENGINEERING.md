# LEGO Chess: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** an image of the English CD, and an install made
  from it. Their hashes are in
  [the first survey](research/first-survey.md#the-copy-studied).
- **The executables:** `Lego Chess.exe` and its three plug-ins: their
  headers, imports and exports, and the code where the survey gives an
  address.
- **The program running** in Reluva's x86 emulator, not on Windows.
- **Published write-ups:** Wikipedia, for the game's history, and the Rock
  Raiders United forum, for the fault in its CD check, which was then found
  in the code. The forum's script for the `.res` archives isn't used
  ([PLAN.md](PLAN.md#decisions)).

## Methods

- **The `.res` archives** worked out from their bytes: the directory's
  records followed from the first to the last on all three archives, until
  every byte of the directory was read and the files' data met end to end,
  with no gap and no overlap.
- **The models and captures:** the program's loaders read for each file's
  layout, then every file read by it, with each offset, count and number
  checked; the faces' flags followed into the DirectX plug-in. What was
  drawn was then looked at: a face the wrong way round or a colour out of
  place shows at once.
- **The opening book** by its values: a move from square to square, the
  numbers that point to others, and a count that agrees with them all.
- **The CD against the install:** every file the CD's two `.Z` archives give
  compared with the one the installer wrote.
- **The trial run:** a small program of our own put the unmodified
  executable on the emulator, listed the calls it made and the files it
  opened, clicked and typed at set times, and kept pictures of the screen.
  Where the program stopped on a fault, the code there was read to see what
  it had been given.
- **The renderers' settings:** the program's own dialog run (`/video`), and
  the registry values it wrote compared with the code that reads them.
- **The input:** each look at the mouse written down against the frames,
  to see which presses the program missed and why.
- **The films** each decoded whole by Reluva's decoders, counting damaged
  frames.

## The tools

`reluva-tool help legochess` lists the engine's commands
(`src/engines/legochess/tools/`).

| Command | What it does |
|---|---|
| `archive` | Lists an archive's files, or writes them to a folder |
| `check` | Reads every file of the game, and names those it can't |
| `model` | What a model has: its parts, and its faces by their textures |
| `puzzles` | The tutorial's puzzles, or one's board and answers |
| `book` | The opening moves the computer knows, after others |
| `saves` | A player's saved games, and their moves |
| `files` | Lists a game folder's files, with their sizes |
| `run` | Runs the program with clicks and keys at set times or as it's told (`-control`), and keeps pictures ([running.md](systems/running.md#trying-it)) |

`reluva-tool pe-info` lists what an executable imports and exports, and
`reluva-tool media-needs` which calls of its Windows media libraries Reluva
lacks.

## Working files not included

- The unpacked archives and disassembly: made from your own copy.
- The trial's program and its pictures: `reluva-tool legochess run` takes
  their place.

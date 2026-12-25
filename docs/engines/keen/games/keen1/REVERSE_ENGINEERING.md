# Commander Keen 1: Marooned on Mars: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The game's files:** release 1.31 from a later CD of the five games.
- **The program,** `KEEN1.EXE`, unpacked by `reluva-tool unlzexe` and read for
  its text, and disassembled where it loads, unpacks, draws text, makes
  sound, and goes from step to step.
- **The original running** in DOSBox 0.74: played step by step, its memory
  read from outside, its screens and its sound recorded.
- **Published write-ups** of the file formats and releases, named on the
  pages that use them. [PLAN.md](../../PLAN.md#sources) lists what is used
  and what is never read.

## Methods

- **The unpacker** was written from the one in the program itself,
  disassembled ([lzexe.md](../../../../common/lzexe.md#sources-and-checks)).
- **The file formats** as published were tried on every file, each read to its
  end and compared with the sizes its own tables give. Where a write-up and
  a file differed, the program was read.
- **Pictures** were compared with the running game's screen, pixel by pixel:
  its map, and pages of its help.
- **Sounds** were compared with DOSBox's recordings, by the length of each half
  wave; **songs** (episodes 4 and 5) by the registers written and when, as
  DOSBox writes them down in its DRO files, against `keen registers`.
- **How the game runs** was read in the program, then tried on records of the
  original played step by step
  ([how episodes 1 to 3 run](../../systems/vorticons-steps.md#sources-and-checks)).
- **What episode 1 does** was read function by function, then written anew from
  notes of the rules, and held to the original in two ways: the same list of
  keys played in both and their records compared step by step, and the same
  keys given to both in real time and their screens compared pixel by pixel.
- **What no level shows** (switches, bridges) was tried in a copy of a level
  changed to have it, in both.
- **The other episodes' programs:** what was found in this one was looked for
  in 2's and 3's by code that differs only in its addresses, then read
  there. Episode 5 was done the same way from 4.
- **The release** was told by the version the program states.

## The tools

`reluva-tool help keen` lists the engine's commands
(`src/engines/keen/tools/`). They work for every episode.

| Command | What it does |
|---|---|
| `reluva-tool keen files <folder> [game id]` | compares each game's files with the release Reluva knows |
| `reluva-tool keen verify <folder> <game id>` | what the launcher's Verify Game Files says |
| `reluva-tool keen check <folder> <game id>` | reads every file to its end, and lists what's in each with a digest |
| `reluva-tool keen export <folder> <game id> <new folder> [list]` | writes everything, or one list of it, as PNG and WAV files |
| `reluva-tool keen registers <folder> <game id> <song>` | lists a song's writes to the AdLib, each with its tick |
| `reluva-tool keen record <folder> <game id> <keys> <record> [seed]` | in episodes 1 to 3: plays a level, or from the map on, from a list of keys, and writes down each step, as `harness/record.py` does for an original |
| `reluva-tool keen play <folder> <game id> <script> <new folder> [save]` | in episodes 1 to 3: plays the whole game from a script of keys and times, and writes the screens it asks for |
| `reluva-tool import <folder> [destination] --game <game id>` | lists what would be imported, or imports it |
| `reluva-tool unlzexe <program> [output]` | unpacks the program, for a disassembler to read |

[tools/keen-re/](../../../../../tools/keen-re/README.md) has the scripts:

| Folder | What it does |
|---|---|
| `harness/` | plays an original from a list of keys and records its state at each step, and compares two records |
| `keys/` | lists of keys |
| `py/` | disassembles an unpacked program, and finds one's functions and data in another |

## Working files not included

- The unpacked program: `reluva-tool unlzexe` makes it from your copy.
- Its listing and the records of the original: the scripts make them.

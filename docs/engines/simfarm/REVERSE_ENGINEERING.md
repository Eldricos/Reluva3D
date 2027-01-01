# SimFarm: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files,** 1.0c for Windows, English: an install, and the CD
  it came from. Its program, `WSIMFARM.EXE`, is a 16-bit NE executable with
  no names of its routines. Addresses are given as segment and offset
  (`35:0000`), the segments numbered from 1 as in the file.
- **The CD's installer script,** `SIMFARM.MST`, plain text: what's copied
  where, and the settings it writes.
- **Published pages,** as references, each fact checked in the files: a
  player's [table of crops](https://www.oocities.org/timessquare/3806/simfarm/sfcrop.htm),
  and [notes on the DOS version's MEGADATA](https://davidgow.net/hacks/sf_megaextract.html),
  whose program's code wasn't read; a
  [player's guide](https://www.dlh.net/nl/cheats/29981/simfarm.html) to the
  Windows version, and [a page of cheats](https://www.dlh.net/nl/cheats/4315/simfarm.html).
- **The printed manual,**
  [scanned](https://archive.org/details/SimFarm_Manual_cbz): what the player
  is told of landing, losing the farm and the speeds.
- **Pictures of the original,** none of them kept here: those in the
  game's help, `WSIMFARM.HLP`, of most of its windows on Windows 3.1 at
  640x480; and
  [six at 800x600](https://collectionchamber.blogspot.com/p/simfarm.html),
  taken in DOSBox. No recording of it moving has been used.
- **A recording of the DOS version,** two hours of one farm from 2022 to
  2036, not kept here:
  [a walkthrough on YouTube](https://www.youtube.com/watch?v=4exn9N8v30E).
  It's another program, with windows and a pace of its own, so it was used
  only for rules, prices and messages, each then looked for in the Windows
  program.

## Methods

- **The program** has 88 segments and 531,720 bytes of code. Segments 1 to
  57, about 417 KB, are the game's, and 58 to 68, about 114 KB, are MFC and
  the C runtime, by what they call *(inferred)*.
- **Which file a routine opens** was found by looking for its name in the
  data segment, then for the code that takes that address.
- **Comparing with the original:** a script plays to what a picture shows,
  with the pointer in the same place, and the two are compared pixel by
  pixel, window by window, once each colour is made one of Windows' 16.
  Differences are then the driver's, the fonts', or Reluva's to mend.
- **What it needs of Windows** was found by giving it to
  [the loader](../../common/x86/ne-loader.md), which names each import
  Reluva doesn't have, and then by running it, as one that's missing ends
  the program with its name when it's called.
- **The damaged instruction** ([running.md](systems/running.md#the-damaged-instruction))
  was found by the program stopping there, and told from the same code
  elsewhere in the segment. Whether the CD or the copy was at fault was
  settled by the error-detecting code of its sector (2732 in the image).
- **The pictures in the crops** were drawn in each arrangement of planes
  and sizes that fits their length, until one gave a picture in all 24.

- **The recording** was read by a picture a second: where the date changes
  gives each week's length, and each window that opens was looked at.

## The tools

`reluva-tool help simfarm` lists the engine's commands
(`src/engines/simfarm/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |
| `play` | Plays the game from a script, and saves pictures of its screen |

`reluva-tool ne-info` lists what the program imports, and its segments and
resources; `reluva-tool ne-disasm` disassembles it.

## Working files not included

The disassembly, and the crops' pictures as drawn: both can be made again
from a copy of the game.

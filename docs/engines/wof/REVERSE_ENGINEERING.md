# Wheel of Fortune: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** a copy of the 1987 release that had been played,
  with three games' puzzles used and two champions. Beside the game's
  files it had two of its owner's: `A`, a listing of the disk, and
  `START.BAT`, which runs `MENU.EXE`.
- **The program running,** on a stand-in for a PC written for this
  (`tools/wof-re/pc.py`).
- **No other source code** was used. Published pages gave only the game's
  publisher, year and kind. One names Softie as its developer; the title
  screen credits Timely Publications, Inc., which the launcher shows.

## Methods

- **The program was unpacked and disassembled** by following its code from
  its start. Its 86 functions between the C library's were read, and given
  names of ours
  ([functions.txt](research/functions.txt)).
- **The data files were compared with the code that reads them,** every
  record of them.
- **It was run with keys from a script.** The stand-in has just enough of
  DOS, the BIOS, the CGA, the timer and the speaker for this one program.
  A whole game by three people was played on it, to a won bonus round and
  a saved champion, and shorter ones with the computer's players.
- **Its screen was recorded** as each drawing function ran, with what the
  function was given, and Reluva made to draw the same
  ([screen.md](systems/screen.md#sources-and-checks)).
- **Then whole games were,** with their keys, sounds and random seeds, and
  Reluva made to play them again
  ([playing.md](systems/playing.md#sources-and-checks)).
- **What it can't show:** text is in another font, as a PC's letters are in
  its ROM; the speaker is logged, not heard; drawing is as fast as the
  processor's speed is set, not as a real PC's memory allows.
- **The puzzle picked first** was found by running a copy with none marked
  as used, twice, with the clock, the speed and the players changed.

## The tools

`reluva-tool help wof` lists the engine's commands
(`src/engines/wof/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |
| `program` | Prints the wheels, the tunes' lengths, and every text with its offset |
| `puzzles` | Lists the puzzles, and which have been played |
| `champions` | Lists the champions |
| `pictures` | Saves the wheel, wedges, hostess and heading as PNG files |
| `tune` | Saves a tune as a WAVE file, as the PC's speaker plays it |
| `font` | Saves Reluva's letters as a PC's ROM has its own, for the scripts |
| `screens` | Has Reluva draw what a script recorded, and compares each screen and its time |
| `games` | Has Reluva play what a script recorded, from the title on, with the same keys, and compares every screen, sound and time, and what was saved |

But for `font`'s, what they save and print is the game's: keep it out of the
repository.

The research scripts are in
[tools/wof-re/](../../../tools/wof-re/README.md): they unpack, disassemble
and run the program.

## Working files not included

- **The unpacked program:** `tools/wof-re/program.py` makes it.
- **Its disassembly:** `tools/wof-re/disasm.py`.
- **Pictures and logs of it running:** `tools/wof-re/pc.py`.
- **Its screens as it draws them:** `tools/wof-re/screens.py`.

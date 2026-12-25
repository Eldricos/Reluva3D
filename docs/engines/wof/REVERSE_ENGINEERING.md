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
- **The stand-in was checked against DOSBox,** an emulator of a whole PC: the
  same keys were typed there, and what it showed and played was filmed
  ([below](#the-stand-in-against-dosbox)).
- **What neither can show:** how fast a real PC of 1987 draws, and how its
  speaker sounds.
- **The puzzle picked first** was found by running a copy with none marked
  as used, twice, with the clock, the speed and the players changed.

### The stand-in against DOSBox

Reluva was compared with the program on a stand-in for a PC, written from the
same reading of the program as these pages. If that reading were wrong
somewhere, both would be wrong the same way. So `tools/wof-re/dosbox.py` plays
the same keys in DOSBox 0.74, which others wrote for any DOS program, and
compares its film with the recording. Four whole games were, December 2026:
`names`, `leave2`, `tie` and `late`.

- **The screens** are the same to the pixel, up to where a second game's random
  numbers part: 2,707 of 2,736. The rest are the first of each, before the
  film begins, 24 where the clock is a second on, and one that's there for no
  time.
- **The waits** between them are the same on average, to 0.1 ms, and none is
  more than 58 ms out. A frame of the film is 17.
- **The notes** have the same pitch and length, to a tick, but for the first of
  each, begun before the film, and one a key cut.
- **A spin,** filmed by itself: its 48 waits are the
  [formula](systems/screen.md#the-wheel)'s, never a tick behind or ahead in
  all.

**What can't be compared so** is what random numbers decide, as they're seeded
from how often a loop ran: where the wheel stops, the computer's players, and
the next game's puzzle.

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
| `games` | Has Reluva play what a script recorded, from the title on, with the same keys, and compares every screen, sound and time, and what was saved. It can save the keys |
| `replay` | Plays the keys `games` saved, and prints a checksum of each screen, the sounds and what was saved |

But for `font`'s and the keys, what they save and print is the game's: keep it
out of the repository.

The research scripts are in
[tools/wof-re/](../../../tools/wof-re/README.md): they unpack, disassemble
and run the program.

## Working files not included

- **The unpacked program:** `tools/wof-re/program.py` makes it.
- **Its disassembly:** `tools/wof-re/disasm.py`.
- **Pictures and logs of it running:** `tools/wof-re/pc.py`.
- **Its screens as it draws them:** `tools/wof-re/screens.py`.
- **Films of it in DOSBox:** `tools/wof-re/dosbox.py`.

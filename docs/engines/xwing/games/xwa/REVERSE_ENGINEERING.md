# X-Wing Alliance: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may
  not be used.

## Sources

- **The game's files:** an install and images of the two retail CDs
  ([README.md](README.md#the-install-and-the-cds)).
- **`XWINGALLIANCE.EXE`** (2,066,944 bytes, whole-file MD5
  `65a99f12b99ef0cb00408c06a64ceb1d`): its imports and strings, its code
  where a run stopped, and the program run in Reluva's x86 emulator.
  It's neither packed nor encrypted, and is loaded at `0x400000`.
- **The game's `README.TXT` and `JOYSTICK.TXT`:** its controls and
  requirements.
- **A recording of the original being played,** for how it looks, sounds
  and is timed ([TESTING.md](TESTING.md#against-a-recording)).
- **Not used, and not to be:** decompilations of the game, and the code
  of mods that patch its program
  ([PLAN.md](PLAN.md#decisions)). No published write-up has been used
  yet.

## Methods

- The CD images read as ISO 9660, and their files compared with the
  install's byte by byte.
- The program run in the emulator by a small host of its own: input
  sent at set seconds, a picture kept every second or so, the files it
  opened and the calls it made logged. Where it stopped, the code there
  was disassembled and read.
- The files of each kind compared with each other, a guess at a field
  tried on all of them, and a kind held to be known only once every file
  read to its last byte. For the missions, the program's readers and its
  writer were read in disassembly, and for the movies, `TGSMUSH.DLL`.
- The campaign tried a mission at a time: a pilot made to stand at each,
  and flown from there; and with copies of the missions, their goals
  changed so that they count as won at once, for what comes after them.
- No write-up of the missions' format was found, or used.

## The tools

`reluva-tool xwing host` runs the retail program
([systems/hosting.md](systems/hosting.md#in-reluva)); `files` lists a folder's
files. `formats` and `movies` read every file of each kind, and `page`
saves a page of the data viewer as a picture.
`reluva-tool sith disasm` disassembles any program from an address on.

## Working files not included

The CDs' extracted files, and the trial's host with its logs and
pictures, kept outside the repository.

# The SimAnt engine

Runs SimAnt's own 16-bit Windows program, from the player's copy, on
Reluva's [Windows 3.1](../../common/x86/win16.md). It's for this one game.
Engine id `simant`, in `src/engines/simant/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| SimAnt | `simant` | Maxis, 1991 | Windows 3 | 1.34, English (its files are of 1992) | Partial: every kind of game starts and plays; none played to a win yet |

Another release for Windows is taken as *unknown release*, by its files'
names. The DOS, Macintosh and Amiga versions are other programs, which this
doesn't run.

## Where it stands

- The tutorial, quick, full and experimental games start and play, with
  the music, the sound effects and every window.
- Games are saved and loaded by the game's own menus.
- Every control can be changed in Game Controls.
- Its help is shown, by F1, its menu, its buttons and the help pointer.

## Using it

**Add Game…** with the folder the game is installed in, the one holding
`SIMANTW.EXE`; or **Import Game…** with it, to copy it. Reluva can't unpack
the original floppy disks: install from them first.

- **Saved games** (`*.ANT`) go in Reluva's own folder for the game. Ones
  already in the game's folder are listed with them, and can be loaded.
- **Screen Size** (Game Settings) makes the desktop the game's windows are
  on larger: 640x480, as the game was made for, 800x600 or 1024x768.
- **MIDI Synthesizer** (Game Settings) is what the music plays on: OPL3
  FM, much as on a sound card of the time, unless you choose Reluva's
  General MIDI set or an instruments file, a sound font (`.sf2`) or DLS
  file of your own, in **Music Instruments**
  ([general-midi.md](../../common/audio/general-midi.md)). A file that
  can't be used is said to be as the game starts, and FM plays.
- **Readme** (Manual and Documents, by the game) shows its `README.WRI` in
  your browser ([winwrite.md](../../common/winwrite.md)).
- **The keys:** [systems/controls.md](systems/controls.md).

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [systems/running.md](systems/running.md) | How the program is run: its files, screen, time and sound |
| [systems/controls.md](systems/controls.md) | Its keys, and how changed ones reach it |
| [systems/help.md](systems/help.md) | Its help, and what it asks for |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `simant.cpp` | The `MetaEngine` (detection, import, checking files, options) and the `Engine` |
| `host.cpp` | The computer the program runs on: input, screen, time |
| `help.cpp` | Its help, over the game |
| `game_folders.cpp` | Where its files are read and written |
| `controls.cpp` | Its controls, and the player's bindings of them |
| `tools/` | `reluva-tool simant` commands (`reluva-tool help simant` lists them) |

## Tests

- `reluva-tests simant` runs its unit tests and its engine test
  (`tests/engines/simant/`).
- `simant.gamedata` plays the game's own files from scripts.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

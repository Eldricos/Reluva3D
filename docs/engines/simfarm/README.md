# The SimFarm engine

Runs SimFarm's own 16-bit Windows program, from the player's copy, on
Reluva's [Windows 3.1](../../common/x86/win16.md). It's for this one game.
Engine id `simfarm`, in `src/engines/simfarm/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| SimFarm | `simfarm` | Maxis, copyright 1993 and 1994 | Windows 3.1 | 1.0c, English | Plays: new farms and the eight scenarios. Its windows match pictures of the original |

Another release of the Windows program is taken for an *unknown release*,
by its files' names. The DOS version is another program, which this doesn't
run.

## Where it stands

- A new farm in any region and each of the eight scenarios play, with the
  music, the sound effects, every window and each disaster.
- Farms are saved and loaded by the game's own menus, and *Continue Game*
  and *Saved Games...* open one from the launcher.
- Its help is read whole, by its menu, F1 and Alt+F1. The CD's User's Manual
  opens from the launcher
  ([help.md](systems/help.md#the-users-manual)).
- Its keys and buttons can be changed in Game Controls, for a controller's
  too.
- It's been compared with pictures of the original, not yet played by a
  person from one year to the next
  ([TESTING.md](TESTING.md#what-needs-a-person)).

## Using it

- **From an install:** *Add Game...* with its folder, or *Import Game...* to
  copy it into the library, with the crops and saved games added to it.
- **From the CD:** *Import Game...* with the CD's drive, a copy of its
  files, or a folder with an image of it (`.cue` or `.iso`). The game is on
  it ready to run, so its setup isn't needed.
- What's copied, and what an install and the CD hold:
  [systems/game-files.md](systems/game-files.md).

- **Saved games** (`*.SFM`) go in Reluva's own folder for the game. Ones
  already in the game's folder are listed with them by the game, and can be
  loaded there; the launcher lists only Reluva's.
- **Game Settings:** *Screen Size*, the desktop's, 640x480, 800x600 or
  1024x768; *Music Instruments*, a sound font of the player's own.
- **Continue Game** starts the program with the farm's name, which it opens
  after its title: that still waits for a click. A farm with a long name or
  a space in it, which only a copy from elsewhere can have, isn't offered.

### The data viewer

`reluva-viewer <game folder>` shows what the game's files hold. Tab goes to
the next page:

- **Farms:** each scenario, and the player's own saved farms, drawn whole;
  and each as the *Map* window has it.
- **Crops:** each crop's pictures and texts.
- **Pictures:** those of the archive and of the program.
- **Texts:** the archive's.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/megadata.md](formats/megadata.md) | `MEGADATA.IDX` and `MEGADATA.EEA`, the archive of tiles, cards and texts |
| [formats/crp.md](formats/crp.md) | `.CRP`, a crop |
| [formats/farm.md](formats/farm.md) | `.SSM` and `.SFM`, a scenario and a saved farm |
| [systems/running.md](systems/running.md) | How the program is run: files, screen, sound, and an instruction damaged on the CD |
| [systems/game-files.md](systems/game-files.md) | The install, the CD, the settings, and what the program opens and writes |
| [systems/controls.md](systems/controls.md) | Its keys and buttons, and the airplane |
| [systems/help.md](systems/help.md) | Its help, what opens it, and the CD's manual |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `simfarm.cpp` | The `MetaEngine`, and the `Engine`, which makes the settings file and starts the program |
| `detection.cpp` | The releases recognised, *Import Game...* and *Verify Game Files* |
| `controls.cpp` | Its controls, for Game Controls |
| `saves.cpp` | The farms *Continue Game* can open |
| `metadata/simfarm.ini` | The launcher's details of the game |
| `formats/` | Readers of the archive, pictures, crops and farms, for the data viewer |
| `pages/viewer.cpp` | The data viewer |
| `tools/` | `reluva-tool simfarm` commands (`reluva-tool help simfarm` lists them) |

## Tests

- `reluva-tests simfarm` runs its unit tests and its engine test
  (`tests/engines/simfarm/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Crop definition:** a `.CRP` file, one crop. The program comes with 24
  and plays with 16 at a time; *Load Crop...* swaps one in.
- **Farm Expert:** the game's own pages of advice, a window with a picture
  and a text for each subject.
- **MFC:** the Microsoft Foundation Classes, the C++ library between the
  game's code and Windows, linked into the program.

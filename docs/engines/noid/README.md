# The Avoid the Noid engine

For Avoid the Noid, the pizza delivery game of 1989 for DOS, and no other
game. It can be played from its title to its end, with its sound. It runs on
code of Reluva's own, not its own program.
Engine id `noid`, in `src/engines/noid/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Avoid the Noid | `noid` | ShareData, 1989 | DOS | 1.1, EGA, English | Playable from the title to the end |

Another release for DOS is taken as *unknown release*, by its files' names.
A version 1.0 is listed by PixelatedArcade, and a box for CGA and Hercules
by Eli's Software Encyclopedia; neither has been seen here. The Commodore
64 game is another program, which this won't run.

## Where it stands

- **Add Game...** finds it, and shows its name, version and details.
- **Verify Game Files** checks every file of version 1.1, and names each
  that's missing or damaged.
- **The data viewer** shows every picture, animation and floor, and plays
  every song, tune and sound.
- **Starting it** shows the credits, the title and the Noid, then the game:
  the street, the building with its Noids, rockets, trap doors, keys, doors
  and phones, floor 29's computer, the roof with its plane, and the last
  door, as an EGA, a CGA or a Hercules shows it, with the music on an AdLib or the
  PC's speaker.
- **Game Controls** puts every key, and the joystick, on any key, mouse
  button or controller.
- **Still to come** is what [PLAN.md](PLAN.md) has next: a whole game played
  by a person. One played by a program matches the original's frame by frame.

## Using it

**Add Game...** with the folder holding `NOID.EXE`. The game came on
floppies as one folder of files, so there's nothing to install or import:
copy the disk's files into a folder.

**The keys** are the game's own ([list](systems/player.md#keys)): the
arrows to walk and climb, **Space** to jump, **Insert** to roll, **Enter**
to unlock a door or answer a phone, **R** to use a Noid Avoider, **F1** for
its help, **Esc** to pause and **Alt-X** to leave. Floor 29's computer takes
its code by the digits and **Enter**. **S** turns all the sound off and on,
**F3** the music and **F4** the tones
([the others](systems/sound.md#the-keys)).

**A controller** is the game's joystick ([how](systems/controls.md)): the
left stick or D-pad to walk, run and take the stairs, **A** to jump (or roll,
with the stick down), **B** for a door or phone, both or **Y** for a Noid
Avoider, **Start** to pause. Floor 29's code still has to be typed on a
keyboard, as in the original.

**Game Controls,** from the game's settings, changes any of these.

**Manual Pause,** there too, has **Pause/Break** stop all of it, sound and
clock included; Esc is the game's own pause.

**Graphics Card,** in the game's settings, chooses the EGA's 16 colours,
the CGA's four, black, cyan, red and white, or the Hercules's black and white,
as the original would show them on such a PC.

**Music Played On,** there too, chooses an AdLib card or the
PC's own speaker, which the game had other tunes for.

**The data viewer** opens in `reluva-viewer`, not in the game: from its
list, or as `reluva-viewer <folder>`. **Tab** switches between its pages:

- **Pictures:** each picture and sprite. Up/Down choose the file,
  Left/Right the picture, Home/End the first and last; **B** changes the
  colour behind a sprite.
- **Animations:** the player's or the Noids' (Left/Right), one at a time
  (Up/Down), at the game's speed. **Space** stops it and **Enter** steps it
  a frame.
- **Floors:** each screen as it's first seen (Left/Right), with the shut
  doors, phones, keys, trap doors and where Noids come in marked (**M**).
  **Space** opens the doors and trap doors and rings the phones.
- **Sounds:** the AdLib songs, the speaker's tunes, the effects and the
  laughs. Up/Down choose one, PageUp/PageDown go a kind at a time, and
  **Space** plays or stops it.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/packed.md](formats/packed.md) | How its pictures and music are packed |
| [formats/pictures.md](formats/pictures.md) | Its pictures, sprites and their masks |
| [formats/sounds.md](formats/sounds.md) | Its songs, tunes, effects and laughs |
| [formats/program.md](formats/program.md) | The tables in its program: floors, animations, phones |
| [systems/screens.md](systems/screens.md) | The title, fades, clock, keys, status bar |
| [systems/player.md](systems/player.md) | How the player moves, and from floor to floor |
| [systems/controls.md](systems/controls.md) | The joystick, the game's cheats, and what Game Controls does |
| [systems/noids.md](systems/noids.md) | The Noids, their rockets, their plane and Noid Avoiders |
| [systems/building.md](systems/building.md) | Doors, keys, trap doors, phones, the computer, the clock, and a game's end, lost or won |
| [systems/sound.md](systems/sound.md) | What's heard when: music, tones, sampled sounds, and the keys for them |
| [PLAN.md](PLAN.md) | What's to be done, in what order, and what was decided |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `noid.cpp` | The `MetaEngine` (detection, checking files) and the `Engine` |
| `formats/packed.cpp` | Unpacking its files |
| `formats/picture.cpp` | Reading and drawing pictures and sprites |
| `formats/speaker_sounds.cpp` | Reading the effects and laughs |
| `formats/program.cpp` | Reading the tables in `NOID.EXE` |
| `game_data.cpp` | All of the above from one folder, and drawing a floor |
| `game/game.cpp` | The game in play: a frame of it, from floor to floor, what's drawn |
| `game/player.cpp` | The player: the keys and the joystick, and what they do |
| `game/noids.cpp` | The Noids, their rockets and their plane |
| `game/building.cpp` | Doors, keys, trap doors, phones, the computer and the last door |
| `game/status_bar.cpp` | The status bar |
| `game/fade.cpp` | The fades |
| `game/console.cpp` | The PC's screen, clock, keyboard and joystick, on Reluva's `System` |
| `game/controls.cpp` | The game's keys and joystick, on the inputs the player has them |
| `game/session.cpp` | From the title to leaving, on those |
| `game/game_sound.cpp` | The AdLib and the PC's speaker, on Reluva's mixer |
| `pages/` | The data viewer's pages (in `reluva-viewer`) |
| `tools/` | `reluva-tool noid` commands (`reluva-tool help noid` lists them) |

## Tests

- `reluva-tests noid` runs its unit tests and its engine test
  (`tests/engines/noid/`).
- `noid.gamedata` checks the game's own files.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Bank:** `MDIDF.BIN`, the music's instruments and songs in one file.
- **Screen:** one of 12: the street, ten of three floors each, the roof. The
  code calls it a floor, as the program numbers them.
- **Storey:** one of a screen's three, 1 at the bottom.
- **Tune:** a list of notes for the PC speaker, where a *song* is the
  AdLib's.
- **Wave:** a place Noids come in: which storey and side, what kind, how
  often.

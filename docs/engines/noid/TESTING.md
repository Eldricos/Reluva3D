# Avoid the Noid: testing

## Automated checks

### Unit tests

`tests/engines/noid/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `noid.unit.detection` | Recognising a made-up install, and Verify Game Files naming what's missing or damaged |
| `noid.unit.packed` | Unpacking files and banks of each kind, and refusing damaged ones |
| `noid.unit.pictures` | Reading pictures, masks and sampled sounds, refusing damaged ones, and drawing, for the EGA and the CGA |
| `noid.unit.program` | Reading the program's tables, and refusing ones that make no sense |
| `noid.unit.game` | The player walking, leaping, climbing and at doors, by keys and by joystick; the cheats, the score, the status bar and what's drawn, the same with each card |
| `noid.unit.controls` | Every control bound, and to nothing twice; keys, held keys and rebound ones, on the keyboard, mouse and controller; the joystick; a start by controller, with a pause |
| `noid.unit.dangers` | Noids coming in, walking, leaping and pouncing; rockets, and how near they have to come; trap doors, keys and doors, each kind of phone, Noid Avoiders, the clock, and Game Over |
| `noid.unit.ending` | The computer, with the right code and a wrong one; the last door's locks and winning; the roof's keys, its plane and its water balloons |
| `noid.unit.screens` | The fades, the keyboard and clock, the title, the help, the pause and what else stops the game, typing the access code, and from the last door to the title, on a made-up game |
| `noid.unit.sound` | Tones, sampled sounds and tunes on one speaker, songs on the AdLib, the keys that turn them off, what the rules ask for, and which song when |
| `noid.unit.pages` | The data viewer's pages, by their keys, and the engine having a viewer |

The songs and the speaker are shared code, tested by
`common.unit.adlib_song` and `common.unit.pc_speaker`.

### The basic engine test

`noid.engine` (`tests/engines/noid/engine.cpp`), without the game's files: a
made-up install is found, checked, unpacked and started, against its record
(`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_NOID=/path/to/noid ctest --test-dir build -R '^noid\.gamedata' --output-on-failure
```

| Step | What it checks |
|---|---|
| `release` | Recognising the release |
| `files` | Every file, and the size and CRC-32 of what each packed one holds |
| `play` | A game won from the title by sent keys (`data/climb-keys.txt`), and when each floor is reached; and five pizzas lost, to Game Over |
| `contents` | Every picture, table, song, tune and sound read, with a checksum of each, and of each floor as drawn |

### What the automated checks don't cover

- How the launcher shows it, and the data viewer in its window.
- That it plays and sounds as the original does. That was compared by hand,
  with films of DOSBox ([noids.md](systems/noids.md#sources-and-checks),
  [sound.md](systems/sound.md#sources-and-checks)).

### When the climb goes wrong

The keys in `data/climb-keys.txt` fit one game to the frame: any change in
how long something lasts, or in what draws a random number, ends the run
early. If the change is right, the keys have to be found again. They came
from a search outside the repository: from the state after each frame, try
every key on a copy of the `Game`, keep the few dozen that got furthest,
and go on from those.

## A playthrough by hand

- [ ] Add the game's folder: its name, version and details show, with an
      icon the launcher draws.
- [ ] Verify Game Files passes. With a file renamed, it names it.
- [ ] Start it: the credits, the title and the Noid come round again and
      again, until a key.
- [ ] On the street: walk, run, jump and roll, with each key.
- [ ] F1 shows the help, Esc pauses, Alt-X goes back to the launcher.
- [ ] The same with a controller: walk with the stick a little way over, run
      with it all the way, jump, roll, take the stairs, answer a phone.
- [ ] In Game Controls, put Jump on another key and on a mouse button, and
      play with them.
- [ ] With Manual Pause on, Pause/Break stops the music and the clock, and
      starts them again. Leaving the window does too.
- [ ] Hear another song on each screen, the score climb, the phones ring and
      the Noid laugh. Esc stops the music, and S all of it. The same with
      *Music Played On* set to the PC's speaker.
- [ ] Play a few floors with *Graphics Card* set to CGA: black, cyan, red and
      white, with nothing left behind by whoever moves. The same with
      Hercules, in black and white, where nobody shows beside an open box.
- [ ] Walk through a few floors, up and down, and see the score climb.
- [ ] Take a key and unlock a door. Answer phones until one is a bomb.
- [ ] Step on a trap door. Let a Noid and a rocket catch you. Use a Noid
      Avoider with R.
- [ ] Lose every pizza: Game Over, and the title again.
- [ ] Note the clues' figures on the way up, and type them at floor 29's
      computer. Answer its phone, and unlock the left door.
- [ ] Take three keys on the roof, under the plane's water balloons. Go back
      down and unlock the last door: the last scene, the time counted out,
      and Game Over beside it.
- [ ] In `reluva-viewer`, every page: pictures, animations and floors look
      right, and songs, tunes, effects and laughs sound right.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1 | Linux | In code, on a copy: each of the 32 files deleted, cut short, and changed in four places. Verify Game Files named it every time |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's window, by sent clicks: its name, icon and details; what Start says; Verify Game Files on a whole copy, and on one with a file missing and one damaged. Not checked: Add Game's own dialog, or by a person |
| 2026-12-25 | 1.1 | Linux, in code | Against DOSBox 0.74-3: all 12 screens' pictures, all 13 songs' register writes and all 13 tunes' notes. What was compared, and how closely, is on their pages ([pictures](formats/pictures.md#sources-and-checks), [songs](../../common/audio/adlib-song.md#sources-and-checks), [tunes](../../common/audio/pc-speaker.md#sources-and-checks)) |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | `reluva-viewer`'s four pages, by sent keys: what they show. Not checked: the sounds by ear, or anything by a person |
| 2026-12-25 | 1.1 | Linux, in code | Against DOSBox 0.74-3's films: every fade, the title loop, the help box, and the player walking, leaping, climbing and at shut doors ([screens](systems/screens.md#sources-and-checks), [player](systems/player.md#sources-and-checks)) |
| 2026-12-25 | 1.1 | Linux, in code | Against 20 films of DOSBox 0.74-3, nearly 16 minutes: Noids, rockets, trap doors, keys, doors, each kind of phone, Noid Avoiders, pizzas lost, the clock running out, Game Over ([noids](systems/noids.md#sources-and-checks), [building](systems/building.md#sources-and-checks)) |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's window, by sent keys: the credits, title and street, 4:3; walking into the building and up to floor 2; Esc; Alt-X back to the launcher. Not checked: F1 there, a controller, full screen, or anything by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's window, by sent keys: into the building, a Noid Avoider, up to floor 2, the fall back through its trap door, Noids coming in, F1's help and Alt-X. Not checked: the rest there, or anything by a person |
| 2026-12-25 | 1.1 | Linux, in code | 48 games of 10 minutes with keys at random, from every screen, under the address and undefined-behaviour sanitizers: nothing found |
| 2026-12-25 | 1.1 | Linux, in code | Against three more films of DOSBox 0.74-3, over 3 minutes: the computer, the roof with its keys, plane and water balloons, the last door, the last scene and its count ([building](systems/building.md#sources-and-checks), [noids](systems/noids.md#sources-and-checks)) |
| 2026-12-25 | 1.1 | Linux, in code | 48 more such games, most from floors 28 to 30 and the roof, with keys and the access code handed out now and then; 9 of them won: nothing found |
| 2026-12-25 | 1.1 | Linux, in code | Against 14 films of DOSBox 0.74-3 with their sound, over 8 minutes: tones, tunes, songs, effects and laughs, and F3, F4, F5, S and Esc ([sound](systems/sound.md#sources-and-checks)). Not checked: F6, or anything by ear |
| 2026-12-25 | 1.1 | Linux, in code | 24 games of 5 minutes with keys at random and sound on, half on each device, under the same sanitizers: nothing found |
| 2026-12-25 | 1.1 | Linux, in code | Against four films of DOSBox 0.74-3 played by its joystick, a minute and a half ([controls](systems/controls.md#sources-and-checks)) |
| 2026-12-25 | 1.1 | Linux, in code | 24 games of 4 minutes with keys and a controller at random, a third of them with the cheats, under the same sanitizers: nothing found |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's window, by sent keys and clicks: Game Controls' list, Jump put on Z there and used in play; Manual Pause with the AdLib and the speaker, going on from the same sound, and leaving while paused; the window losing the focus; the cheats, and starting at floor 1 and on the roof. By a virtual controller: past the title, walking, a Noid Avoider, pause and help. Not checked: a real controller, or anything by a person |
| 2026-12-25 | 1.1 | Linux, in code | A whole game won from the title, in Reluva and in DOSBox 0.74-3, by the same keys in the same frames: the same state after each of 2,008 frames, the same score, and the same pictures ([building](systems/building.md#sources-and-checks)). F6, Ctrl-J, Alt-K, Alt-M, Alt-N and 000, in the original's memory. Not checked: a whole game by a person |
| 2026-12-25 | 1.1 | Linux, in code | As a CGA's, against films of DOSBox 0.74-3: a whole game won by the same keys, pizzas lost on floors 19 to 24 and the roof, each kind of phone, doors, Noid Avoiders, the help box, every fade ([building](systems/building.md#sources-and-checks), [screens](systems/screens.md#sources-and-checks)) |
| 2026-12-25 | 1.1 | Linux, in code | 27 games of 4 minutes as a CGA's, with keys and a controller at random, under the same sanitizers: nothing found |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's window: *Graphics Card* among the game's settings, and the title and street in the CGA's colours. Not checked: anything by a person |
| 2026-12-26 | 1.1 | Linux, in code | As a Hercules's, against nine films of DOSBox 0.74-3, over 6 minutes, dot for dot: the title's loop, pizzas lost, phones, doors, Noid Avoiders, the help box, the last door and the count ([building](systems/building.md#sources-and-checks), [screens](systems/screens.md#sources-and-checks)). Not checked: a whole game, or the computer's box |
| 2026-12-26 | 1.1 | Linux, in code | 27 games of 4 minutes as a Hercules's, with keys and a controller at random, under the same sanitizers: nothing found |
| 2026-12-26 | 1.1 | Linux, on a virtual screen | In Reluva's window, as a Hercules's: the credits, title and first floor, 4:3. Not checked: anything by a person |

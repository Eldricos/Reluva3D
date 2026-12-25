# Platformer: sound and music

> **Status:** done · **Code:** `src/engines/platformer/audio/sound.cpp`, `src/engines/platformer/sample/music.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The game makes a sound for each thing that happens, and plays MIDI
music: a level's `music`, the map's and the title's from game.ini. The
main menu's Options turns either off.

## How it works

### Sound effects

Each sound has a name; a game's own `sounds/<name>.wav` is played where
it has one, else the engine's. The engine's are made when the game starts,
of square waves stepped and swept in pitch, as a PC's speaker would play
them:

| Names | When |
|---|---|
| `jump`, `land`, `pogo`, `bump`, `ledge` | Moving: a jump, a hard landing, a bounce, a head on a ceiling (or, on the map, an entrance done already), grabbing a ledge |
| `shoot`, `shot-hit`, `no-ammo`, `stun` | A shot, it meeting a wall, no shots left, an enemy hit |
| `points`, `drop`, `life`, `key`, `ammo`, `goal` | Collecting each item; `life` for any extra life, `key` for a holder taking a gem too |
| `door`, `switch`, `checkpoint`, `teleport`, `exit`, `enter` | A door opening, a switch, a checkpoint, a teleporter, an exit, an entrance |
| `die` | Losing a life |
| `menu-move`, `menu-pick` | The menus |

A WAV can be any Reluva's sound decoder reads (`src/audio/decode.h`); one
it can't is logged, and the engine's played instead. Each sound plays one
at a time, as a speaker would: made again, it starts over.

### Music

`.mid` files in the game's `music/`, standard MIDI files of type 0 or 1,
played through Reluva's FM synthesiser, looping. The same tune going on
from one screen to the next isn't started again.

The sample game's four tunes are written in its source, as notes, and
saved as MIDI files when the game is made ([sample-game.md](sample-game.md)).

## In Reluva

`SoundPlayer` (`src/engines/platformer/audio/sound.cpp`) plays both through
Reluva's mixer; `makeBuiltinSound` makes the engine's sounds. The MIDI
files are read and played by `src/audio/midi_file.h` and
`src/audio/midi_player.h`.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` checks the sample's
  tunes are MIDI files Reluva reads; how they sound was not tested.

## Open questions

- None of the sounds has been listened to in a playthrough by hand
  ([TESTING.md](../TESTING.md#what-the-automated-checks-dont-cover)).

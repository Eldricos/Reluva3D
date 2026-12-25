# Platformer: sound and music

> **Status:** done · **Code:** `src/engines/platformer/audio/sound.cpp`, `src/engines/platformer/sample/music.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

The game makes a sound for each thing that happens, and plays MIDI
music: a level's `music`, the map's and the title's from game.ini. The
main menu's Options sets how loud each is, or turns it off; the editor's
level tried plays both at full, whatever the game's Options say.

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
| `door`, `switch`, `tick`, `checkpoint`, `teleport`, `exit`, `enter` | A door opening, a switch or floor plate (and its target switched back), a timed switch's or a plate's time running, a checkpoint, a teleporter, an exit, an entrance |
| `secret`, `break`, `spring`, `splash`, `swim` | A secret area found, a breakable tile broken, a spring's throw or bounce, falling into water fast, a stroke in water |
| `die` | Losing a life |
| `menu-move`, `menu-pick` | The menus |

A WAV can be any Reluva's sound decoder reads (`src/audio/decode.h`); one
it can't is logged, and the engine's played instead. Each sound plays one
at a time, as a speaker would: made again, it starts over.

Check ([objects.md](objects.md#checking-a-game)) names a file in
`sounds/` the engine never plays: one that isn't a `.wav` (the only kind
it looks for), one not named as a sound, with the name meant when one is
a letter or two from it ("jumps.wav ... (jump.wav?)"), and one it can't
read; and in `music/`, a file that isn't a `.mid` or can't be read as
MIDI. The editor's Art panel plays each sound and tune
([editor.md](editor.md#the-art-panel)).

### Music

`.mid` files in the game's `music/`, standard MIDI files of type 0 or 1,
played looping on the instruments the player chooses with the
launcher's Music Instruments, a sound font (`.sf2`) or DLS file, for all
the engine's games or for one; left empty, on Reluva's FM synthesiser.
Instruments that can't be read are said to be, in a message, as the game
starts, and the music plays on the FM synthesiser instead; so does a
level tried from the editor. The same tune going on from one screen to
the next isn't started again.

The sample game's four tunes are written in its source, as notes, and
saved as MIDI files when the game is made ([sample-game.md](sample-game.md)).

## In Reluva

`SoundPlayer` (`src/engines/platformer/audio/sound.cpp`) plays both through
Reluva's mixer; `makeBuiltinSound` makes the engine's sounds. The MIDI
files are read and played by `src/audio/midi_file.h` and
`src/audio/midi_player.h`. The engine's option is
`settings::kMidiInstruments` (`engineOptions` in
`src/engines/platformer/platformer.cpp`); the engine reads the file once
with `audio::loadInstruments` and gives it to the game and the editor.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` checks the sample's
  tunes are MIDI files Reluva reads, that a tune plays on the
  instruments given, and without any on the FM synthesiser, and that the
  volumes are the mixer's for effects and music, set to full again by the
  next player on the same mixer, as the editor's after the game; the engine
  test's `music instruments` case runs a game with a file that can't be
  read, which is said to be, and the game goes on. How they sound was not
  tested, nor a real sound font.

## Open questions

- None of the sounds has been listened to in a playthrough by hand
  ([TESTING.md](../TESTING.md#what-the-automated-checks-dont-cover)).

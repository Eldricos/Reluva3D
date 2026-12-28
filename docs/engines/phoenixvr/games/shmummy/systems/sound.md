# The Mystery of the Mummy: sounds and music

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/sounds.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code · **Confidence:** confirmed unless marked

## Overview

The game plays its sounds (doors, steps, a clock, the river), its
messages' voices and one music at a time, all WAV files
([tga-wav.md](../formats/tga-wav.md)) in the level's folder. The scripts
play them with the `SH_` commands, filled in at start-up (0x427180):
`SH_Play_Sound`, `SH_Stop_Sound`, `SH_Play_Music`, `SH_Stop_Music`.

## How it works

### The channels

The engine (0x43cd60) has 127 channels for sounds, each knowing its
file's name in upper case and when it started: a new sound takes a free
one, or, all taken, the one that started longest ago. Its count of
times is kept; 0 plays it over and over (0x43ceb8). Each frame, after
the drawing (0x43fc15, 0x43cb60), a sound that has ended with a count
left has it lowered, and plays again on its channel, its start time as
it was, until the count comes to 0 and the channel is free: so a count
of *n* plays it *n* times. The music's channel is counted with the
sounds' (128 channels).

Going to another warp stops nothing: neither the loop's event 3 nor
`Goto_Warp` and what it calls (0x40d344, 0x438af0, 0x43c100, 0x438a30)
reaches a sound. A sound stops by itself, by name, or when all stop
(0x43cfe0, only before a load's sounds are started, 0x40d54b, and by
the engine's `Stop_Sound`); at a level's end the ones played over and
over and the music are stopped ([saves.md](saves.md#a-levels-end)),
and one played once goes on. Stopping a sound by
name (0x43cef0) stops the one of that name that started longest ago;
stopping all (0x43cfe0) stops the 127. The music has a channel of its
own (0x43d020): a new one stops the one before.

### The scripts' commands

- **`SH_Play_Sound(file[, volume[, loops]])`** (0x413270): the file in
  the level's folder (`<game>\<level>\<file>`, 0x47dc8c); `volume` not
  looked at, the game's sound volume (1 at start, a loaded game's after it,
  0x47cdf8, 0x40f186) used
  instead; `loops` read as `atoi` reads it, 1 when not given. The scripts
  give `(file)` and, 7 times, `(file,100,0)`: the hum of electricity,
  a fire, a magnet, boiling water. Through 0x411a60: a sound the scripts started over
  and over (a list at 0x48b750) isn't started again until it's stopped;
  one with `loops` 0 is added to it.
- **`SH_Stop_Sound(file)`** (0x413360) stops it by name and takes it
  off the list.
- **`SH_Play_Music(file[, volume[, loops]])`** (0x413530, 0x413620):
  `loops` 0 (over and over) when not given, the game's music volume
  (0x47cdf4, a loaded game's, 0x40f176) the volume; the music played last (a list of one, 0x48b990)
  isn't started again, even once it's over, until `SH_Stop_Music`; other
  music stops it and takes its place. The scripts give `(file,MUSIC,0)`.
- **`SH_Stop_Music(...)`** (0x413870) stops it, whatever its argument.
- **A message's voice** ([messages.md](messages.md)) is played once on a
  sound channel, the one before stopped by name, at the sound volume
  (0x412ae7), as is the noise of an item taken (0x4119df): the same call
  as `SH_Play_Sound`'s (0x401a9b, with 0x47cdf8; 0x4132fa), so a voice
  is as loud against the sounds as its file is.

`Play_Sound`, `Stop_Sound`, `Play_Music` and `Stop_Music`, the engine's
own (0x4491f0 to 0x449610), take their volume in hundredths and the file
as given. The scripts use **`Play_Sound(file[, volume[, loops]])`**
twice, in level 5, for `noise1.wav` and `ogon1.wav`: the volume 100 and
`loops` 1 when not given, and nothing kept of it, so it starts however
often it's asked. Its file is opened as named, so from the program's
working folder, which a level's start makes the level's own folder
(0x40b639, `%s\%s\`): the same file `SH_Play_Sound` would play. Its volume
isn't the options' sound volume, as `SH_Play_Sound`'s is.

One sound the scripts name isn't among the game's files: level 3's
`metal-lever3.wav`, for the bar's tiles in their places (`enigma3w.vr`).
The English CD has no file of that name in any folder.

## In Reluva

`src/engines/phoenixvr/game/sounds.cpp`: `Sounds` is the channels and
the music over Reluva's mixer, the files found in any case and decoded
once; the speech goes as the mixer's speech, the music as its music and
the rest as its effects, each at the options' volume, a loaded game's
after a load. `src/engines/phoenixvr/game/game.cpp` gives the
`SH_` commands and the two lists, and `Play_Sound`, whose volume is the
mixer's effects' volume times its own, the options' still counted.
`Sounds::step`, once a step, plays a sound again while its count lasts;
the scripts give only 1 and 0. The engine opens the
system's sound at start, and plays on silent without it.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#messages-and-sound));
  the scripts, read.
- **How it was checked:** the unit tests (`phoenixvr.unit.sounds`,
  `phoenixvr.unit.game`): the channels taken and given way, a sound
  stopped by name in any case, all stopped, a count of 3 played three
  times, the music in place of the other; the lists: a sound played over and over not started again, the
  music not started again until stopped; `Play_Sound` started each time.
  In level 5, both of its sounds found. Against recordings of the
  original (another release, its sound mixed in): each of the levels'
  voices and sounds looked for in the recording's sound by
  cross-correlation, and set beside what Reluva starts on the moves of
  [TESTING.md](../TESTING.md#a-playthrough-by-hand) (`play`'s `sounds`).
  Every voice and sound is heard as its file, at its own pitch, and all
  at one level against each other, voices, sounds and music alike, the
  stereo files too (in each recording within about a tenth, the
  options at full); each of Reluva's messages from `Display_Message`
  has its voice, an item's none; the music starts again just after a
  movie that stopped it (level 1's safe: the movie ends at 77.1
  seconds, the music back at 77.4), and level 4's changes from
  `level4tr.wav` to `level4.wav` as the script says. What Reluva plays
  and the recording doesn't, and the other way round, is down to the
  players' ways through: the recording's player tried more things.
  Movies' sound comes 0.46 seconds after their first frame in the
  recording, and a sound the script starts just before a movie 0.16
  seconds after it. That is the recording's own lag: a message's box and
  its voice start in the same step of the game
  ([messages.md](messages.md)), and in the
  recording the voice comes 0.26 to 0.46 seconds after the box (six
  messages of level 3); a movie's file has its sound from the first frame
  on, a sound chunk beside each picture. Level 3's music jumps back 35.7
  seconds at 636.9 seconds, while the general menu is open, and loops on
  from there: the recording is cut there, the hand jumping across the
  menu between two frames and the system's own pointer showing, so about
  73.6 seconds are missing (35.7 short of a whole loop of 109.3)
  *(inferred)*.

## Open questions

None.

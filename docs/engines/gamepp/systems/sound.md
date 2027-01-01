# Game++: sound effects and speech

> **Status:** partial · **Code:** `src/engines/gamepp/world/sound_environment.cpp`, `src/engines/gamepp/commands/sounds.cpp` · **Checked against:** Force Commander 1.0 (US) hosted, its first tutorial · **Confidence:** from the code

What's heard apart from the music: which file is played, when, how loud
and from which side. The music is in [music.md](music.md).

## Overview

The files are in two folders of the archives, `Sound Effects` in the main
one and `Voice Lines` in the one for speech
([game-files.md](game-files.md)). A script plays one in one of two ways:

- **By itself**, through the libraries Sound effect (`0x307`) and Voice
  (`0x308`).
- **By what happens to whom**, through the Sound Environment (`0x38f`): an
  object with a list of the files for each thing that can happen to each
  kind of unit, one list for effects and one for speech. The mission's
  sounds and its speakers go this way.

| Command | What it does |
| ------- | ------------ |
| `0x307`/`0x0`, `0x1` | Plays an effect (0x5e4910); the second with whether it's played over and over, its speed, volume and pan, in hundredths (0x5e4990) |
| `0x307`/`0x2` | Plays an effect at a place (0x5e4b20) |
| `0x307`/`0x14` | How far off those are no longer heard (0x5e2e50) |
| `0x307`/`0x5` | Stops all of a file's (0x5e4be0) |
| `0x308`/`0xa` | Plays a line of speech (0x5e2620) |
| `0x38f`/`0xa`, `0xb` | Starts the list of effects, or of speech |
| `0x14`, `0x15` | Adds a file to it (0x5b7c10, 0x5b7de0) |
| `0x19`, `0x1a` | Where the camera is, and its yaw |
| `0x23`, `0x24`, `0x25` | Asks for an effect at a place, for a line of speech, or for a line with a silence after it |
| `0x28`, `0x29` | Plays what's been asked for (0x69c200, 0x69c210), once a frame |
| `0x32`, `0x34`, `0x37` | What's being said, whose line it is, and about what |
| `0x3c`, `0x3e` | Stops the speech; the second forgets what's waiting too |

A command gives a file by the number of its name in the script it's in.

## How it works

### Choosing

A file is added with the thing that happens, a number for whose it is, a
priority of 0 to 15 and a volume, and an effect with two distances from
the camera too. What's asked for takes the first that matches whose place
is between its distances (0x69bc80). Up to 8 with the same nearer distance
are alike, and one of them is taken by chance. The volume falls evenly
from the nearer distance to the further, where it's 0. The pan is how far
to the right of the camera the place is, as a share of its distance along
the ground. With both distances the same it's heard the same everywhere.

### At a place

A shot's sound is played by itself, at a place (0x6ae1f0): in the middle,
and the quieter the further off, to nothing at the distance set. What it's
far from should be the camera, but nothing in the program sets that place,
and in its memory during a mission it's still the map's corner. So a shot
is loudest there, and with the scripts' distance of 225 most of a map is
silent.

### Playing

Each priority has its own row of what's been asked for. Of effects, 8 are
played a frame at most: the oldest of priority 0, then the newest of each
of the others in turn. What's left is dropped, but for priority 0, which
waits for the next frame.

Only one line of speech is spoken at a time, chosen the same way once the
last has ended. So what's told in a mission, of priority 0, is never lost,
and a unit's answers are if someone is speaking.

A line lasts as long as its file, in eighths of a second and rounded up
(0x67e51e), and the silence asked for. One too quiet to play, at 0.02 or
less, counts as 32 eighths.

The volumes of effects and of speech, from the options, are multiplied by
that of all sound when a sound starts.

### Subtitles

`subtext.txt` has what's said in each file, a line each: the file's name
in capitals without its extension, a tab, and the text. The speaker's head
in the panel and the subtitles follow whose line is being spoken.

## In Reluva

`SoundEnvironment` chooses and keeps the rows; `SoundCommands` plays on
Reluva's own mixer, and counts time in the game's frames, where the
program reads the clock. With no sound to play on, each line still takes
as long. Chance is Reluva's own ([scripts.md](scripts.md)).

## Sources and checks

- **Where the facts come from:** the program's code at the addresses given,
  the scripts, and the files.
- **How it was checked:** in the first tutorial the speaker's lines come as
  in the hosted game: its second reminder 266 frames after the line before,
  and the third 242 after that, in both. The speaker's head, the hint and
  its box then look as the hosted game's. `gamepp.unit.sounds` tries the
  choosing, the loudness, by both ways, the sides and the rows.
- **Not checked:** how it sounds, which nobody has listened to.
- **Confidence:** from the code.

## Open questions

- How Miles, which the program plays through, turns a volume and a pan into
  loudness: Reluva takes them as shares *(guessed)*.
- How many sounds the program plays at once; it ends the oldest to make
  room, and Reluva plays them all.

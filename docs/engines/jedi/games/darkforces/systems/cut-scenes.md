# Dark Forces: how a cut scene plays

> **Status:** done · **Code:** `src/engines/jedi/game/` · **Checked against:** the original running in DOSBox, in all 40 scenes · **Confidence:** confirmed unless marked

## Overview

The program plays the scenes of `CUTSCENE.LST`
([cutscene-lst.md](../formats/cutscene-lst.md)) one after another. Each is a
film ([film.md](../formats/film.md)) that moves pictures about on a screen of
320 by 200, changes its colours, plays sounds, and tells the music when to go
on ([cutmuse-txt.md](../formats/cutmuse-txt.md)). This page is what the
program does with those files.

Addresses are `DARK.EXE`'s, but for those given as `IMUSE.ENG`'s, the sound
engine in `IMUSE.EXE`, which are for it loaded at `0x10000`.

## How it works

### One scene after another

At `0x9d2ba`, for a scene's number:

1. 0 ends it, as does a number that isn't in the list.
2. If the scene has a music sequence, that becomes the sequence.
3. The archive and the film are opened. If one isn't there, all of it ends
   *(from the code)*.
4. The sounds' volume becomes the player's for cut scenes, and the music's
   the list's, out of 100, of the player's
   ([jedi-cfg.md](../formats/jedi-cfg.md)). With the player's at 0 the music's
   isn't set (`0x9d40c`), and stays the missions'.
5. The film plays, and then the scene it names as next, or the one for a
   player who skips.

**Keys** (`0x9c6ed`):

| Key | What |
|---|---|
| Space, left mouse button | On to the next scene |
| Esc, Enter, right mouse button | To the scene the list has for skipping. It has none for any, so the scenes end |

A key is acted on once the frame it came in has been shown.

### Time

The program counts an interrupt that comes 145.65 times a second. The list
gives each scene a speed from 4 to 20, and a table (`0x9d0c0`) how long a
frame lasts, in halves of an interrupt:

| Speed | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Halves | 42 | 49 | 40 | 35 | 31 | 28 | 25 | 23 | 20 | 19 | 17 | 16 | 15 | 14 | 13 | 12 | 12 |

A frame starts on a whole interrupt, so an odd number is rounded up: speed 10
is 13 interrupts, 89 ms. Time a frame takes beyond its own, in a slow cut say,
isn't made up for later (`0xc8519`).

Each frame is got ready, sounds and music told, before the program waits for
its time to be shown, so they're heard a frame ahead of the picture.

### Pictures

**Each frame** (`0xb380b`), a picture's speed is added to its place, and an
`ANIM`'s to the number of its picture, which starts again after the last
(`0xa7b1e`); then the commands due are done, in the order of the film's
parts. The pictures are drawn on a page wiped to colour 0, from the largest
layer to the smallest. Of those with the same layer, the film's first is in
front.

**Bringing it to the screen** (`0x9fcd8`). Without a cut, only what's needed
is copied, and what the program leaves out can be seen:

- Only the areas where the frame has a picture are looked at. Two of them
  that overlap by half the smaller, both ways, become one (`0xa1a0e`). After
  a cut of picture 4 or more, those of the frame with the cut are, too.
- In those, only pixels that differ from the last frame are written, four at
  a time (`0xd16a4`).
- After a cut of picture 0 to 3, all of the next frame's areas is written.
- Each scene takes the screen to show the last page of the one before as it
  was *drawn* (`0x9fb95`). Where that was never shown, something of the older
  scene stays: stars and a planet of `rob1` are there throughout `jabba1`.

### Cuts

A film's cut names how the picture changes, and how the colours do. It's done
within the one frame, in steps:

| Picture | Steps |
|---|---|
| 0, 1 | 1 |
| 2 | 16 |
| Others | 32 |

At each step the colours are worked out, and sent to the display if any has
changed, which waits for the display's next refresh, 70.09 a second
(`0xd054c`). So 32 steps with changing colours take 0.46 seconds.

**The colours** (`0xc5c79`), in the display's 6 bits. The films use 1, 3 and
4; 2 and 5 are from the code alone.

| Number | What |
|---|---|
| 1 | The new ones, at once, halfway |
| 2 | The old ones to black, then black to the new ones |
| 3 | The old ones to black |
| 4 | Black to the new ones |
| 5 | The old ones to the new ones |

**The picture** (`0xc63f8`). The films use 1, 2, 3, 12 to 14, 17, 21 to
23, 26, 27 and 29; the rest are from the code alone.

| Number | What |
|---|---|
| 1 | The new one, whole, from the first step |
| 2, 3 | The new one, whole, halfway |
| 4, 5, 6, 7 | It slides in from the right, left, top or bottom |
| 8, 9, 10, 11 | It slides in from the bottom left, bottom right, top left or top right corner |
| 12, 13, 14, 15 | It's uncovered in place from the left, right, bottom or top |
| 16 to 19 | It's uncovered from a corner, in the order of 8 to 11 |
| 20, 21, 22 | It opens from the middle: sideways, up and down, or both |
| 23, 24, 25 | It doesn't change: only the colours do |
| 26 and up | The new one, whole, at every step |

A film starts with all colours black. A palette that changes without a cut is
there at once.

### Text crawl

The picture `textcraw` in scene 30, 298 by 440 pixels, is drawn leaning back
(`0xcf282`), on rows 30 to 198 of the screen. For row y:

- **Distance:** z = 12600 / (y − 29) / 0.9.
- **Row of the picture:** its height − z − 430, and a quarter of how far the
  film has moved it up from row 200.
- **Columns:** the whole picture is 30,984 / z pixels of the screen wide, with
  its middle on the screen's.
- **Light:** beyond a z of 100 the colours get darker *(from the code)*.

All of it is in 16.16 fixed point, and rounded where the program rounds.

The text would move by a whole number of rows, but each time it's drawn the
program adds how late the frame was, in halves of an interrupt, to the
fraction of its place (`0xcf1d5`). A frame at speed 10 is always one late.

### Sounds

**Playing.** Command 25 or 28 starts a sound at volume 127 in the middle, or
as the command says. The same sound can play over itself. What a later
command sets is for the newest (`IMUSE.ENG` `0x15188`); a stop is for all
(`0x14f7f`). A fade down to 0 stops it.

**At a film's end** its sounds stop, but for those with command 24 above 0,
which last until the end of the next film (`0x9d232`).

**Speed.** Every sound plays at 10,989 samples a second, whatever its file
says, as the sound engine sets the card up once ([voc.md](../formats/voc.md)).

**Loudness.** A volume of 0 to 127 is taken in 17 levels: 0 as 0, and others
as an eighth of them, rounded down, plus 1. The pan is taken in 17 places
from left to right, on a quarter of a circle, so that a sound in the middle
has 11/16 of its level on each side (`IMUSE.ENG` `0x186c0`).

### Music

`CUTMUSE.TXT` has sequences of cues. A scene that names the sequence that is
already playing leaves the music alone; another ends it (`0x242fa`). A film's
cue command names a cue of the sequence by its place in it, from 1 (`0x243c8`):

- **0** stops the music. The cue already given last changes nothing.
- **The first cue given of a sequence** starts its piece at the beginning.
  What its line says is passed over.
- **Any other** does what its line says
  ([cutmuse-txt.md](../formats/cutmuse-txt.md#behaviour)).

The music plays on iMUSE ([the shared page](../../../../../common/audio/imuse.md)).

## In Reluva

- `CutScenes` (`src/engines/jedi/game/cut_scenes.h`) plays scenes from any
  one on; *Play* starts with scene 10.
- `FilmPlayer` (`src/engines/jedi/game/film_player.h`) makes each frame's
  picture and says which sounds and cue are due; `Transition`
  (`src/engines/jedi/game/transition.h`) brings it to the screen;
  `src/engines/jedi/game/text_crawl.cpp` draws the crawl.
- `FilmSounds` and `SceneMusic` play the sounds and the music. Voices have
  the launcher's volume for speech, other sounds that for effects, on top of
  the game's own.
- **The music's synthesizer** is Reluva's FM one, or the player's own sound
  font (*Music Instruments*).
- **A scene whose archive is missing** is passed over
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).
- `reluva-tool jedi scenes <install>` plays them all at once, without a
  window, and says when each came on and what it showed; `--shots`, `--wav`
  and `--music` write out pictures, the sound and the notes, and `--volumes`
  sets the player's.

## Sources and checks

- **Where the facts come from:** `DARK.EXE`, `IMUSE.ENG` and `SB16.WDR` (a
  sound card's driver, also in `IMUSE.EXE`) at the addresses given.
- **How it was checked:** the original was recorded in DOSBox, and the same
  scenes played by `scenes`. All 40 scenes were recorded, five of them with
  both lists, the ones the game plays only in its missions by way of a list
  of our own.

  | What | Recorded | The same in Reluva |
  |---|---|---|
  | Pictures, every pixel | 15,806 | 15,756. The rest were caught while the screen was being changed |
  | Notes sent to a General MIDI synthesizer: instrument, key, velocity, volume and pan | 19,097 | 19,087. The rest fall in the instant a scene changes. In the game's own opening each lasts as long, within 50 ms; elsewhere 40 don't, where the music changes later for loading, or after a note the original left hanging |
  | Plays of sounds: which, on which side, at what speed | All 219 of the films | Every one that others don't cover: nearly all within 45 ms of its place in the scene, the furthest 76 ms |

  The player's volumes were tried on the first 40 seconds of the opening. With
  the music's at 64 its 800 notes have the same volumes in both. With the
  sounds' at 64 a sound is 0.55 times as loud in Reluva; in the original 0.56
  where it's quiet, and up to 0.65 where the sums are bent
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).

  Within a scene, pictures come within 70 ms of the original's, without
  drifting apart. The original takes 20 to 200 ms more between scenes, to load
  the next.
- **By the tests:** `jedi.unit.cut_scenes` and `jedi.engine`, on made-up
  scenes ([TESTING.md](../TESTING.md)).

# Dark Forces: music (`.gmd`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/music.cpp` · **Checked on:** all 55 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

The music, as notes for a General MIDI synthesizer: a MIDI file of format 2
([the shared page](../../../../../common/audio/midi.md)) in a wrapping of its
own, with iMUSE's messages among the notes
([the shared page](../../../../../common/audio/imuse.md)). They're in
`SOUNDS.GOB`: the cut scenes', named in [`CUTMUSE.TXT`](cutmuse-txt.md), and
the levels' (`STALK`, `FIGHT` and `BOSS` with a number).

## Layout

Sizes are 4 bytes, the high ones first, as MIDI's.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MIDI` |
| 4 | 4 | Size of what follows |
| 8 | 4 | `MDpg` |
| 12 | 4 | Its size |
| 16 | 1 each | The programs the music uses, from 0 |
| | | A MIDI file of format 2, from its `MThd` |

What these files use of MIDI:

- **480 ticks** to a quarter note, and 4 beats to a measure throughout.
- **A track is a piece** that can be played by itself. The game calls them
  A, B, C in order.
- **At most 15 parts** with a program. Channel 10 never has one, and plays
  the drums.
- **iMUSE's jumps,** with which the music repeats, or goes on to another
  piece, and its markers. In the levels' music the markers' texts name moves
  between the pieces (`to B`, `stalk trans 10`):
  [music.md](../systems/music.md#from-one-tune-to-the-other).

The last tracks of `STALK-04.GMD` and `STALK-10.GMD` stop in the middle of a
message, in the original's files too.

## In Reluva

- `parseMusic` (`src/engines/jedi/formats/music.h`) takes the wrapping off and
  has the shared `audio::readMidiTracks` read the rest. A track that's cut
  short is kept up to there. The list of programs is passed over: Reluva's
  synthesizers have every program ready.
- The data viewer's *Music* page draws a track's notes and jumps, and plays
  from it on the FM synthesizer.
- `reluva-tool jedi formats <install> gmd` reads them all.

## Sources and checks

- **Where the facts come from:** the files; and `IMUSE.ENG`, from the game's
  `IMUSE.EXE`, for the messages.
- **How it was checked:** every file read to its end, and its list of programs
  compared with those its tracks set, the same in all 55; the cut scenes'
  music compared with what the original sends to a synthesizer
  ([cut-scenes.md](../systems/cut-scenes.md#sources-and-checks)), and so with
  the levels' ([music.md](../systems/music.md#sources-and-checks)); and
  `jedi.unit.films`, on one made in the test.

## Open questions

None.

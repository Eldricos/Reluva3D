# Scooby-Doo! Jinx at the Sphinx: films (`.MMF`)

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/films.cpp` · **Checked on:** every film in the four files played through, and some looked at by eye frame by frame (December 2026) · **Confidence:** from the code unless marked

## Overview

The game's films, its cut scenes of whole frames, are in four MMFW
resource files ([mmfw.md](mmfw.md)): `Mummy_HD.MMF` on the hard disk
with 4 films, and `Mummy.MMF`, `Mummy_01.MMF` and `Mummy_02.MMF` on the
CD with 10, 19 and 43. Each has the files' header, offsets, and names
and times, then the films' table below, then the films. They aren't the
three AVI logos the game plays at its start
([mms.md](mms.md#the-entries)).

## Layout

### The table

Read at `0x408c50`. As with pictures, a field at a time for all *n*
films, the fields read whole and in turn coming to the first film's
data in all four files *(confirmed)*.

| Size | Field |
|---|---|
| 2 | 9, or the program refuses the file |
| *n* | The film's kind ([The kind](#the-kind)): 0 or 4 |
| *n* | Where its colours come from, as a picture's last byte ([pictures](mmp.md#the-palette)): 0 in every film (`0x408a50`, `0x408a80`) |
| 8 × *n* | The film's frame: top, left, bottom, right (read at `0x42afe0`): 0, 0, 480, 640 in every film |
| 4 × *n* | The size of the player's buffer for a frame's packed bytes, from 207,345 to 1,543,466 ([The frames' buffer](#the-frames-buffer)) |
| 4 × *n* | A byte for each of four sound tracks ([The sound](#the-sound)) |
| 2 × *n* | The sound's lead, in milliseconds: 1,500 in every film ([Reading ahead](#reading-ahead)) |
| 4 × *n* | How many bytes to read before it starts, from 186,080 to 6,331,716 ([Reading ahead](#reading-ahead)) |
| 2 × *n* | A rate to read at: 500 in every film ([Reading ahead](#reading-ahead)) |
| 2 | How many shared palettes follow: 0 in all four files |

### The kind

| Bits | What they mean |
|---|---|
| 0 | A palette: the frame's pixels a byte each, else 4 (`0x408a30`, read at `0x407e50` and used at `0x425da0`). 0 in every film |
| 1 and 2 | How the film is clicked on, as a picture is ([pictures](mmp.md#clicking)): 0 in 43 films, 2 in 33 (`0x408ab0`, read at `0x40a76c` and `0x425110`) |

### The frames' buffer

The player sets a buffer of the table's size aside when it opens a film
(`0x40a813`). It gathers a frame's packed bytes there when they don't
lie whole in what it has read of the film (`0x40b391`, `0x40b9ee`). The
size is at least the biggest frame's packed size in every film, and
equal to it in three *(confirmed)*.

### Reading ahead

When a film starts, the player reads ahead of it (`0x408108`, and
again at `0x4082c0` and `0x408390`):

- the bytes the table gives,
- plus the lead times the rate times 16, over 125: 96,000 bytes for
  1,500 and 500 (`0x408280`),
- rounded up to a multiple of 4,096, and no more than the film.

To the game, the rate then reads as 64,000 bytes a second *(inferred)*.
The films' own bytes fit it as 500 bytes a millisecond instead (below).

The player keeps the lead too, when the film has sound (`0x40a8a1`), and
uses it twice more:

- **Each track's buffer** holds the lead's worth of its sound: its
  bytes a second (11,025 times the rate's 1, 2 or 4, times 2 for 16-bit
  samples and 2 for two channels) times the lead, over 1,000, rounded
  up to a multiple of 4,096 (`0x41d100`, given the lead at `0x40a9ae`).
- **When the frames fall behind:** after it has read the chunks whose
  time has come, if the next frame's time is more than the lead behind
  the clock, the player stops every track still playing (`0x40ae21`,
  stopping each at `0x41c410`). Its sound buffered ahead has then run
  out.

The table's bytes fit its rate as 500 bytes a millisecond. Say each
chunk, the time chunks too, has to be read by the time the film's
clock stood at when the chunk before it was read. Then reading at
500,000 bytes a second from the start, a film needs the most, over its
chunks, of the chunk's end less 500 times that time. Every film's
table gives at least that much, and 31 give exactly that. In 18 of
those it is only the first frame, its sound and the time it is shown
at; in 13 a stretch later in the film needs more. The other 45 films
are given from 2,624 to 3,196,004 bytes more. They end inside a chunk
in 56 of the 76 films *(confirmed)*.

The extra comes from what the film holds, not from its file or its
place in it. `BDtravelRtrnNothing` and `BDtravelRtrnSubsqnt` begin with
the same 123 chunks but for the last, a frame 2,432 bytes bigger in the
first; their tables differ by those 2,432 bytes, and both are given
162,520 more. Every chunk due a frame or more sooner, up to 39, gives
none of the 45 *(confirmed)*.

### The entries

A film is a run of chunks, each a mark (`0xf789`), its kind (2 bytes)
and its size (4 bytes), then that many bytes. The player reads them in
turn and acts on each by its kind (the switch at `0x40b0ac`):

| Kind | Count | What it holds |
|---|---|---|
| 10 | 76 | A whole frame, the first chunk of every film: its size packed and its size (4 bytes each, 640 × 480 × 4), then its pixels packed as a picture's are ([pictures](mmp.md#the-pixels)), padded to 4 bytes (`0x40b2c0`) |
| 11 | 11,325 | The changes from the frame before: its size packed and its size, ten rectangles (top, left, bottom, right), then the changes packed the same way, padded to 4 bytes (`0x40b850`) |
| 6 | 18,048 | A time, in milliseconds from the film's start: the frame as it stands is shown then, and counted (`0x40c250`): the count is what starts a track's run of sound (`0x40aec0`) |
| 8 | 29 | A time alone: it sets the film's clock, as kind 6 does, so the player reads no further until then, but counts no frame shown (`0x40c360`) *(from the code)*. No film changes its frame after one before the next time, so the frame shown stays *(confirmed)* |
| 2 | 31,048 | Some of a track's sound ([The sound](#the-sound)) |
| 3 | 443 | A track's number: its sound stops there (`0x40be90`) |
| 7 | 76 | The end, the last chunk of every film |

Kinds 0, 1, 4, 5 and 9 have places in the switch but are in no film.

- **A frame** is 4 bytes a pixel, as a picture's colours are: how
  see-through, 0 in every film, then red, green and blue.
- **The changes**, unpacked, are runs, each a skip and a count (2 bytes
  each, the count signed), in bytes from where the last run ended: a
  count of 0 or more is that many bytes, which follow; below 0, it is
  the 4 bytes that follow, a colour, over that many bytes. The
  rectangles are where the frame changed, for the player to draw
  again; the runs don't need them.
- **The frames' times** are mostly 83 ms apart, twelve a second: 17,129
  steps of 83, then 506 of 67, 227 of 100 and a few others.

### The sound

A film has up to four sound tracks. Each track's byte in the table
says how its sound is stored (read at `0x408b40` to `0x408ba0`, and
turned into a player at `0x407f20`):

| Bits | What they mean |
|---|---|
| 0 and 1 | Its rate, by a code: 1 in every track. The player turns 0, 1 and else into 1, 2 and 4 (`0x407f20`), as a sound's codes are 11,025, 22,050 and 44,100 a second ([sounds](mma.md#the-flags)). The game, run to its opening film, made the film's tracks' sound buffers at 22,050 a second, which fits the chunks' sizes to the frames' times *(confirmed)* |
| 2 | 16-bit samples, set in every track |
| 3 | Two channels |
| 4 | A byte a sample, decoded as the SoundBytes sounds are ([sounds](mma.md#the-entries)); else 16-bit samples, big-endian |
| 6 | The track is there: the tracks are those up to the first byte without it (`0x408b20`) |

As letters, the bytes are `U` (a byte a sample, one channel), `E`
(16-bit, one channel), `M` (16-bit, two channels) and `]` (a byte a
sample, two channels): `UEMM` in 23 films, `UEM` in 21, `UE` in 27 and
`U` in 5. The player gives every track a sound channel of its own
(`0x40a920`) *(from the code)*, and they hold different sounds: in 65
of the 67 films with both `U` and `E`, the two differ in length.

A chunk of kind 2 is its size, its track's number and a frame's number
(4 bytes each), then the sound's bytes. A track plays in runs: the
first chunk of a run gives the frame it starts at, counting the
frames shown from 0, the film's start; the chunks after it carry on
from where the last ended, most with the number -1, until kind 3 stops
the track (`0x40bbb0`). In every film each of the 443 runs starts with
a number and ends with a kind 3, and each later chunk's number is the
frame its sound reaches, to the millisecond, counting kind 6's frames
and not kind 8's *(confirmed)*.

Each track plays at one of the player's volumes, set as the film
starts by its number: tracks 0 and 1 at Dialog's, 2 at Sound Effects',
3 at Music's (0x434f40 on the screens, 0x440ffe in a sequence)
*(from the code)*. In the hosted game the opening film, with Dialog at
0, kept only its music and effects, its second part's sound falling
from about 5,400 to between 800 and 1,900, as Reluva's mix gives; with
Music at 0, only the first part's opening music went *(confirmed)*.

Each track's decoder is made once, as the film opens (`0x40a938`), and
a run's first chunk only gives it bytes (`0x40bd38`, `0x407a90`): a
SoundBytes run's steps go on from the last sample of the track's run
before, 0 only at the film's start (`0x42c550`, `0x42c570`)
*(from the code)*. Reluva does the same; for the game's 76 films it
makes the same sound as starting each run from 0.

The chunks come about 1.5 seconds of sound ahead of the frames they go
with: in the rug seller's film the first frame comes after 19 chunks of
83 ms. The table's 1,500 is that lead, in milliseconds *(inferred)*
([Reading ahead](#reading-ahead)).

## In Reluva

- `src/engines/scoobydoo/formats/films.cpp` (`FilmFile`, `FilmDecoder`,
  `FilmPlayer`, `decodeFilmSound`) reads the table, shows a film's
  frames in turn and mixes its tracks' sound, in two channels, each run
  from its frame's time and each track at a share it is given: the
  viewer's Scenes page gives them the player's volumes as the game
  does, and its Films page plays them as recorded. It reads each film whole, so it has no need of
  the buffer's size or of reading ahead.
  `reluva-tool scoobydoo mmf-film <game folder> <file> <entry> <folder> [frames a second]`
  writes a film's frames as PNG files at a steady rate, twelve a second
  unless asked, and its sound as `sound.wav`, and
  `reluva-tool scoobydoo mmf-check <game folder> <file>...` plays every
  film through. `mms-scene-play` shows the films a sequence plays
  ([systems/scripts.md](../systems/scripts.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** the player's code read from its
  instructions, starting from the classes' names in `Scooby.exe`
  (`MM2DFilmPlayerMolecule`, `MM2DFilmSoundSourceSoundBytesUncompress`),
  and written out in our own words above; the four files compared with
  each other.
- **How it was checked:** a script of our own counted the chunks of all
  76 films, their kinds and times, checked each run of sound against the
  frames' times, and each film's biggest packed frame against its
  buffer's size, and worked out what reading each film at a given rate
  needs before it starts, for rates from 100 to 500 bytes a
  millisecond. `mmf-check` plays every film through, and some were
  written out by `mmf-film` and looked at by eye, frame by frame: the
  bazaar's rug seller, the pizzeria, the van crossing the desert.
  `scoobydoo.unit.films` on a film built in the test. The game itself
  wasn't run to a film to compare its frames; it was run to its opening
  film to see the sound buffers it made for it.

## Open questions

- Why 45 films are given more bytes before they start than reading at
  500 bytes a millisecond needs: the extra fits no time, chunk or
  rate found.

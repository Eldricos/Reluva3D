# Knights of the Old Republic: films (`.bik`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 63 films in `movies/`: every header, frame index and audio packet length, and `movies.2da`; none decoded · **Confidence:** confirmed unless marked

## Overview

The films are Bink files, all 63 of revision `i`, in `movies/`. Together
they are 676,538,564 bytes and 54,508 frames, about 30 minutes. The
program plays them with `binkw32.dll`, Bink 1.5v, which it imports
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-program)).

## Layout

### The header

Laid out as [bink.md](../../../../../common/video/bink.md) describes, in
every file:

| Field | Here |
|---|---|
| Signature | `BIK`, then `i` |
| File size − 8 | The file's, in all 63 |
| The frame count, and again | The same twice |
| The largest frame | The largest frame's size, from the index |
| Width and height | 640 × 272 in 53; 640 × 360 in 5 (`02`, `09`, `31a`, `50`, `56b`); 640 × 480 in 4 (`biologo`, `hspace`, `leclogo`, `legal`); 640 × 432 in `repcom` |
| Frame rate | 2997/100 in 62; `hspace` has 1912200/63803, 29.9704 |
| Flags | 0: none has an alpha plane |
| Audio tracks | One in 62, none in `legal` |

The one track is stereo, with flags 0x7000: 0x2000 (stereo), 0x1000
(DCT), and 0x4000, which [bink.md](../../../../../common/video/bink.md)
doesn't name. Its rate is 44,100 Hz in 60 films, 48,000 in `56b` and
22,050 in `repcom`. Its id is 0.

### The frames

- Each film has one key frame, its first.
- The index has one entry more than the frames: after the last frame's
  offset comes the file's size, in all 63. Its offsets rise.
- Every frame's audio packet fits in the frame, and over each film the
  packets' decoded sizes add up to as long as its video.

| Film | Frames | Seconds | Bytes |
|---|---|---|---|
| `01a` | 3,606 | 120.3 | 42,101,388 |
| `hspace` | 3,187 | 106.3 | 43,366,768 |
| `31a` | 2,856 | 95.3 | 37,699,920 |
| `repcom` | 2,543 | 84.9 | 27,141,024 |
| `50` | 2,035 | 67.9 | 25,986,776 |
| The shortest, `07_2` | 96 | 3.2 | 890,284 |

### `movies.2da`

A table in `data/2da.bif`, with 107 rows labelled by films' names, and
four columns: `strrefname`, in every row the number of a string in
`dialog.tlk` (the eight looked at are films' titles); `strrefdesc`, empty
in every row; `alwaysshow`; and `order`. 57 of the 63 films have a row
(`live_1a` and `live_1c` in another case than the files'); `05_1c`,
`05r`, `56b`, `biologo`, `leclogo` and `legal` don't. 50 rows name films
that aren't in the install. `alwaysshow` is 1 for `hspace` and `repcom`
only. It is the list of films the options let a player watch again, by
its columns *(inferred)*.

`swkotor.ini`'s `[Movies Shown]` has 11 keys, `Movie 0` to `Movie10`,
all 0 ([files.md](files.md#the-ini-files)).

## In Reluva

Reluva's Bink decoder ([bink.md](../../../../../common/video/bink.md))
decodes all 63 films: `reluva-tool odyssey media <game folder> -films
[-hash]` reads every frame and the sound of each, 54,508 frames and 30.3
minutes, none failing; `-hash` adds an MD5 of every frame's pixels and
the sound's samples, which the game-files test records. The data
viewer's film page plays each with its sound, timed by the sound.

## Sources and checks

- **Where the facts come from:** the files, read as
  [bink.md](../../../../../common/video/bink.md) gives the container, and
  `movies.2da` found through `chitin.key` and its BIF as
  [key.md](key.md) gives them. The table is in the binary form
  (`2DA V2.b`), not the text form of BioWare's *2DA File Format*; its
  column names, row labels and cells were read out, 57 of the labels
  are the films' names, and every `strrefname` is under the string
  table's count.
- **How it was checked:** a throwaway reader over all 63 films: the
  header's fields, against the file's size and the frame index; every
  frame's offset and key bit; each audio packet's length against its
  frame, and the packets' decoded sizes summed. The video wasn't decoded.

## Open questions

- What the track flag 0x4000 means.
- How the program uses `movies.2da`'s `order` and `alwaysshow`, and
  which film each `Movie` key in `swkotor.ini` stands for.

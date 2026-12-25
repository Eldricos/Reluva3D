# Dark Forces: the cut scenes' scripts (`FILM`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/film.cpp` · **Checked on:** all 40 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

One scene: which pictures, colours and sounds of its `.lfd` archive
([lfd.md](lfd.md)) are in it, and what each does at which frame. A scene of
[`CUTSCENE.LST`](cutscene-lst.md) names the archive and the film. What the
commands come to on the screen is in
[cut-scenes.md](../systems/cut-scenes.md).

## Layout

All numbers are 2 bytes, signed, unless the table says otherwise.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | 4 |
| 2 | 2 | Length, in frames |
| 4 | 2 | How many parts |
| 6 | | The parts |

After the last part comes one more that isn't counted, of 18 bytes, its type
`END` and its name `UNTITLED`.

### Parts

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Type of the file: `VIEW`, `DELT`, `ANIM`, `CUST`, `PLTT` or `VOIC` |
| 4 | 8 | Its name; a 0 ends a shorter one |
| 12 | 4 | Size of the part, with this header |
| 16 | 2 | Kind: 2 for `VIEW`; 3 for `DELT`, `ANIM` and `CUST`; 4 for `PLTT`; 5 for `VOIC` |
| 18 | 2 | How many commands, the end's among them |
| 20 | 2 | Their size in bytes |
| 22 | | The commands |

`VIEW` and `CUST` aren't files: the first is the screen itself, whose
commands are the cuts, and the second stands for nothing that's drawn, and
has the cues of the music.

### Commands

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Size, with this header |
| 2 | 2 | Which command |
| 4 | | Its values |

A command is done at the frame that the last *time* before it gave. Times
only go up. In two films, `brief1` and `exp3xx`, some are past the film's
length, and are never reached.

| Number | For | What | Values |
|---|---|---|---|
| 2 | All | End of the part's commands | |
| 3 | All | Time | Frame, from 0 |
| 4 | Pictures | Place | x, y, and 1/256ths of each |
| 5 | Pictures | Speed, added to the place each frame | As the place |
| 6 | Pictures | Layer: the larger, the further back | Layer |
| 7 | `ANIM` | Which of its pictures | Picture, and 1/256ths of one |
| 8 | `ANIM` | How many pictures on, each frame | As the picture |
| 9 | `CUST` | Cue of the music, by its place in the sequence ([cutmuse-txt.md](cutmuse-txt.md)) | Cue |
| 13 | Pictures | Show or hide | 1, 0 |
| 14 | Pictures | Turn over left to right, and top to bottom; the second does nothing *(from the code)* | 1 or 0, twice |
| 15 | `PLTT` | Its colours become the screen's | |
| 18 | `VIEW` | Cut ([cut-scenes.md](../systems/cut-scenes.md#cuts)) | How the picture changes, how the colours do |
| 20 | `VOIC` | Stop | |
| 24 | `VOIC` | Above 0 at the start, the sound goes on past the film's end. It's 2 for voices, 1 for other sounds | Number |
| 25 | `VOIC` | Play | 1; volume, 0 to 127; volume to fade to, and in how many 1/60ths of a second |
| 28 | `VOIC` | Play from one side | As 25; then pan, 64 the middle; pan to go to, and in how many 1/60ths |

In 25 and 28, a volume, a pan or a time of 0 is one not given *(from the
code)*. The program has other commands that no film uses: 10, 11, 12, 16, 17,
19 (play), 21 (volume), 22 (fade) and 23. `brief1` has one of number `0x800D`,
which does nothing.

## Behaviour

In `DARK.EXE`, loading is at `0xca4d8` and `0xca98a`; the commands at
`0xcddcb` (pictures), `0xcd95e` (the screen), `0xcdc12` (colours) and
`0xce105` (sounds).

A sound that isn't in the film's own archive is looked for in one opened
beside it: `BIGSFX.LFD` where there is one, and else `JEDISFX.LFD`
(`0xc8884`). A film with a file that's nowhere isn't played.

## In Reluva

- `parseFilm` (`src/engines/jedi/formats/film.h`) reads one, and refuses one
  that's cut short, whose times go back, or that has a command without all
  its values. Commands that do nothing are kept, and ignored.
- `FilmPlayer` (`src/engines/jedi/game/film_player.h`) plays one, a frame at
  a time.
- The data viewer's *Films* page steps through the frames, or plays them
  without sound, with the parts that are told something in each.
- `reluva-tool jedi formats <install> film` reads them all.

## Sources and checks

- **Where the facts come from:** the files; `DARK.EXE` at the addresses
  given; and the
  [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs)
  for the layout.
- **How it was checked:** every film read to its last byte, and played
  against the original
  ([cut-scenes.md](../systems/cut-scenes.md#sources-and-checks)); and
  `jedi.unit.films`, on one made in the test: whole, cut short at each byte,
  and damaged.

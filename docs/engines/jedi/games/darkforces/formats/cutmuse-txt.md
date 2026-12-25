# Dark Forces: the cut scenes' music (`CUTMUSE.TXT`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/lists.cpp` · **Checked on:** the one in `DARK.GOB` (12 sequences, 51 cues) · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

Which music the cut scenes have, as text: a *sequence* for scenes that play
one after another, and in it the *cues* that their films give in turn.

## Layout

In `DARK.EXE`: `0x25360`. There's no version. Lines are read as a level's
are ([lev.md](lev.md#layout)), and any but these are passed over, comments
from `//` among them:

| Line | What |
|---|---|
| `SEQUENCE:` n | Its number, 1 to 20, as `CUTSCENE.LST` has it ([cutscene-lst.md](cutscene-lst.md)) |
| `CUE:` name | A piece of music, a `.GMD`'s name without its ending; at most 20 to a sequence |
| c n c n | The line after a `CUE:`, a character and a number twice |

## Behaviour

A cue is given by the films ([cut-scenes.md](../systems/cut-scenes.md#music)).
The first given of a sequence starts its piece from the beginning, whatever
its line says. Any other does what the line says, by the first character
(`0x243c8`):

| Line | What | Cues that have it |
|---|---|---|
| `Z` … | The music stops | None |
| `.` … | It fades out in 2 seconds *(confirmed)* | 2 |
| `!` … | In 1 second | None |
| `?` … | In 1, 2 or 3 seconds, by chance | None |
| `0` … | Nothing changes | None but two first ones |
| `1` …, or both numbers 0 | If the cue is of another piece, that starts. If of the one playing, the next of its jumps kept for this is taken: iMUSE's hook 1 ([imuse.md](../../../../../common/audio/imuse.md#how-it-works)) *(confirmed)* | 12 |
| A letter, a number, twice | If the cue is of another piece, that starts. If of the one playing, and it hasn't come to the first place yet, it goes to the second at once. A place is a track, `A` the first, and a measure in it *(confirmed)* | 25 |

## In Reluva

`parseMusicSequences` (`src/engines/jedi/formats/lists.h`) reads it. The data
viewer's *Texts* page shows it, and `reluva-tool jedi formats <install> txt`
reads it. `SceneMusic` (`src/engines/jedi/game/scene_music.h`) does what its
cues say.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the file;
  and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** the file read, and its music compared with the
  original's as the scenes play
  ([cut-scenes.md](../systems/cut-scenes.md#sources-and-checks)); and by
  `jedi.unit.texts` and `jedi.unit.cut_scenes`, on lists made in the tests.

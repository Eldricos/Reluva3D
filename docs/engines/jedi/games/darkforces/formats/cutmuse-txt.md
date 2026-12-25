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

The line after a cue says from where in the music, a part's letter and a
place in it, to go where, the same way *(published)*. Some have meanings of
their own *(published)*:

| Line | What |
|---|---|
| `0 0 0 0` | Nothing changes |
| `1 0 0 0` | On to the next part |
| `. 0 0 0` | The music fades |

## In Reluva

`parseMusicSequences` (`src/engines/jedi/formats/lists.h`) reads it. The data
viewer's *Texts* page shows it, and `reluva-tool jedi formats <install> txt`
reads it. The music itself is for phase 3 of [PLAN.md](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the address given; the file;
  and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** the file read; and `jedi.unit.texts`.

## Open questions

- What a cue does exactly: iMUSE's own part, to be traced in phase 3.

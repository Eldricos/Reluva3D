# Dark Forces: sounds (`.voc`, `VOIC`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/sound.cpp` · **Checked on:** all 254 `.voc` and 173 `VOIC` in the copy at hand · **Confidence:** confirmed unless marked

## Overview

Sounds and speech, as Creative Voice files
([the shared page](../../../../../common/audio/voc.md)). The game's own are
`.voc` files, 247 in `SOUNDS.GOB` and 7 in `DARK.GOB`; the cut scenes' and
menus' are the `VOIC` files of the `.lfd` archives ([lfd.md](lfd.md)).

## Layout

What these files use of the format:

- **Samples** of 8 bits, one channel. All but one play at 10,989 or 11,111
  a second (rate codes 165 and 166); `QUARTER.VOC` plays at 22,222 (211).
- **Versions** 1.10 and 1.20, with the first block at 26.
- **Loops without end,** in 40 of them: a repeat's start (block 6), the sound
  (block 1) and the repeat's end (block 7), some with a sound before the
  repeat.
- **The end** is always given, by a block of type 0.

`DEFV0000.VOC` has no bytes at all.

## In Reluva

- `parseSound` (`src/engines/jedi/formats/sound.h`) refuses a file that
  stops before its last block, then has the shared `audio::decodeVoc`
  decode it. A file with no bytes is silence.
- The data viewer's *Sounds* page shows each one's shape, with the part
  that loops marked, and plays it.
- `reluva-tool jedi formats <install> voc` and
  `reluva-tool jedi formats <install> voic` read them all.

## Sources and checks

- **Where the facts come from:** the files, block by block.
- **How it was checked:** every file decoded to its last block; and
  `jedi.unit.pictures`, on a sound made in the test: whole, cut short at
  each byte, and damaged.

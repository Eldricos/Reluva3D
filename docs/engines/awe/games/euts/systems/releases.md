# Evil Under the Sun: the releases

> **Status:** done · **Code:** `src/engines/awe/euts/euts.cpp` (the releases' table) · **Checked against:** the English retail install and the same install with patch 1 applied, compared file by file and function by function · **Confidence:** confirmed (compared byte for byte); the executable's changes from the code of both builds

## Overview

Two English releases are known: the retail one (`euts.exe` built 27
September 2007) and the same install with the publisher's patch 1
(January 2008, about 9 MB). The patch replaces the executable with one
rebuilt on 5 December 2007 and changes no other file.

## How it works

### What the patch changes

Every file of a patched install was compared with the retail one's: the
sizes of all 9,617 and the contents of each file under 3 MB that isn't a
picture, a sound, a movie or a model (2,058). Only `euts.exe` differs,
679,936 bytes before and 667,648 after.

The two executables' functions were matched in address order and each
pair that differed was read. Almost all the differences are the
compiler's: moved addresses, other registers, small functions inlined or
split out. Three things changed:

- **The notebook's contents.** In the retail build the contents list
  wrapped to a new page past y 565, its rows' clicks tested on the page
  shown (`0x420410`). The patched one (`0x4203f0`) has no pages: each
  row is tested where it is drawn. The list is never that long in the
  English tables.
- **Characters from 1,000 up.** The retail build's text code moved a
  character of code 1,000 or more down by 744 to its font's glyphs 256
  to 511 (measuring at `0x4101e0` and `0x4102f0`, drawing at
  `0x410428`). The patched one uses the code as the glyph. No English
  text has such a character.
- **The renderer.** The device's set-up (`0x401d10` in both) also logs
  its largest texture and whether it has dynamic textures, managed
  resources and blits from system memory. The library code (the C
  runtime) is a later build. This may be the "whiteout" a player
  reported the patch fixed on their card; it doesn't change what is
  drawn.

Nothing else differs: the scripts, the dialogue, the inventory, the
puzzles, the saves, the keys, the timings and the constants the game's
code reads are the same.

## In Reluva

- The releases' table has both; `reluva-tool detect` names a patched
  install "Agatha Christie: Evil Under the Sun, patch 1".
- Nothing else is needed. Reluva's notebook contents have no pages and
  its text no remapping, as the patched game's; its renderer is its own.
  The addresses in Reluva's comments and in these pages are the retail
  build's.

## Sources and checks

- The patched install compared with the retail one by the size Google
  Drive gives each file and by SHA-1 of the small ones.
- The executables disassembled with `objdump`, matched function by
  function with the addresses taken out, and the differing pairs read.
- The game-files steps on the patched install (`RELUVA_EUTS=<patched>
  ctest -L gamedata`), records in
  `tests/engines/awe/data/gamedata/euts-english-patch-1/`: the same as
  the retail's but the release's name; the route plays to the credits.

## Open questions

None.

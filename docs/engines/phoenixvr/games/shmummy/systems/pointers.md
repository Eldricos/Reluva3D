# The Mystery of the Mummy: the pointers

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/pointers.cpp` · **Checked against:** game.exe's code; the five pictures with their hot points, drawn in the viewer over level 1's hall · **Confidence:** confirmed for the pictures, their hot points and the choice; the drawing's blend inferred

## Overview

The game draws its own pointer over the view: Holmes's hand holding a
pipe over nothing, and over a hot spot a hand ready to act, to take, a
magnifying glass or a tool, as the scripts choose. Windows' cursor is
hidden, except in pointer mode 0 ([panorama.md](panorama.md#the-pointers-modes)).

## How it works

### The pictures

- **64 pointers** (+0xa49c), each a picture with a hot point, the pixel
  that points, from its top left; a picture's hot point is its middle
  until it's set (0x44b760, 0x43ee20). A pointer may have several frames
  (0x44b760's second argument); `Load_Cursors` gives each one.
- **`Load_Cursors`** (0x412480) loads five, from `data\Sprites\` in the
  game's folder:

  | Pointer | File | Hot point | Its picture |
  |---|---|---|---|
  | 0 | `cursor_none.tga` | 12, 19 | A hand holding a pipe |
  | 1 | `cursor_action.tga` | 4, 6 | A pointing hand |
  | 2 | `cursor_take.tga` | 10, 16 | A hand ready to take |
  | 3 | `cursor_look.tga` | 10, 11 | A magnifying glass, its lens's middle |
  | 4 | `cursor_tool.tga` | 1, 7 | A hand with a wrench, its tip |

  They're 48 x 48, the first 60 x 60, 32-bit Targa with alpha
  ([tga-wav.md](../formats/tga-wav.md)). Their colours are kept in 16 bits
  for the screen, their alpha in 8 (0x44b8e9 to 0x44b990).
- **Others:** `level5\cursor_precise0.tga` and `cursor_precise1.tga`, and
  the items and pictures the scripts make pointers of with
  `SH_Sprite_Cursor` and `Cursor_Item` (level 3), are still to be read.

### Which is shown

- **`SH_Cursor_Set(kind, n)`** (0x413160): `kind` is the name
  `_ON_IDDLE` or `_ON_TEST`, compared as it's written; anything else is
  taken as `_ON_IDDLE`. The pointer over nothing (+0xa5a0) or over a hot
  spot (+0xa5a4) becomes `n` (0x43edf0). They're 0 and 1 at first
  (0x438498), as every level sets them too.
- **Each frame** (0x43d4c0): if the pointer was over a hot spot this
  frame (+0xa5a8, set by the hot spots' tests, 0x43d856 and 0x449bc0)
  and the test's pointer is loaded, it's that one; otherwise the idle
  one, so a test's pointer not loaded shows the idle one. An idle
  pointer not loaded shows nothing: the loading screen hides the
  pointer with `sh_cursor_set(_ON_IDDLE,10)`.
- **The scripts** change the test's pointer as the pointer comes over a
  hot spot and leaves it: its `[in]` sets 2, 3 or 4, or 0 when there's
  nothing to do there, its `[out]` 1 again. Of the 1,007 calls with
  `_ON_TEST`, 576 set 1, 190 set 0, 98 set 3, 84 set 2 and 59 set 4.

### Where it's drawn

- **By the mode** (0x43d51e): in modes 1 and 2 the pointer is a picture
  placed by the pointer's angles (the renderer's +0x7c and +0x80), so it
  lands where the pointer is in the window; in mode 3, one placed in the
  window, at (320, 240), the middle (+0x94, +0x98); in mode 0 none.
- **Drawn last**, over everything else (0x44c003), the hot point at the
  place: the picture sized by the window's width over 640 and height
  over 480 (0x4767fc, 0x4767f8), and its hot point with it (0x44c040).

## In Reluva

`src/engines/phoenixvr/game/pointers.cpp`: `Pointers` holds the 64 and
the two chosen, and picks the one shown; `loadCursors` is
`Load_Cursors`; `pointerPlace` and `drawPointer` place and draw it,
blended by its alpha. The data viewer draws it looking round a panorama,
the idle one over nothing and the hand over a hot spot.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-pointers));
  the scripts' calls counted over all six (`Script.lst` and the levels').
- **How it was checked:** the five pictures drawn at a large size, each
  hot point on what points (the lens's middle, the wrench's tip, the
  finger's); in the viewer, level 1's hall looked round, the pipe over
  nothing and the hand over the hot spots. The unit tests
  (`phoenixvr.unit.pointers`): the choice and its fallbacks, loading the
  five with their hot points, the drawing's place, size and blend, and
  the place by mode.

## Open questions

- How the pointer's alpha is blended by OpenGL (0x444850 builds the
  picture to draw); Reluva blends it as alpha usually is.
- `SH_Sprite_Cursor` and `Cursor_Item`, which make a pointer of an
  item's or a picture's sprite, and level 5's precise pointers.
- What the globals 0x47ce00 and 0x47ce04, where `SH_Cursor_Set` also
  keeps its numbers, are for: likely the saves.

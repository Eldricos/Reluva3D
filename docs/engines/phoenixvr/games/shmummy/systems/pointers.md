# The Mystery of the Mummy: the pointers

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/pointers.cpp` · **Checked against:** game.exe's code; the five pictures with their hot points, drawn in the viewer over level 1's hall · **Confidence:** confirmed for the pictures, their hot points, the choice and the drawing's blend, read from the code; the files' folder read from the code, and seen running for `Sprite_Load`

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
- **`Cursor_Load(n, file, hotX, hotY)`** (0x447ca0) loads one of the
  level's own: `n` from 0 to 63, or the script's error "not a cursor
  number (0 - 63)"; the hot point the middle when it isn't given (three
  arguments, not five). Its files are the level's, beside its script, as
  `Sprite_Load`'s are: both give the name as written to the renderer
  (+0x70, 0x44b760), which opens it with `CreateFileA` as it is
  (0x44a970), so in the working folder, which a level's start makes the
  game's folder and the level's (`%s\%s\`, 0x40b639). Level 5
  loads two for its grid puzzle: 5, `cursor_precise0.tga`, a hand with a
  white chalk, and 6, `cursor_precise1.tga`, one with a black pencil,
  hot points (3, 3), their tips; `cursor_set(_ON_TEST,DRAW_MODE)` shows
  the one chosen, `DRAW_MODE` 5 or 6.
- **`Cursor_Close(n)`** (0x447e50, 0x43ed80) empties one; no script
  calls it.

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
- **`Cursor_Set(kind, n)`** (0x447f30) is `SH_Cursor_Set` with both
  read as values, so `_ON_TEST` (a constant, 1) or a variable: level 5's
  puzzle passes `DRAW_MODE`.
- **`Cursor_Item(item, state, n)`** (0x411de0, 0x421700): `state` 0 to 3
  is the item's state 0, 1, 3 or 5 (0x411e5c's table); past 3 nothing
  happens. The inventory is searched for the item, in two lists
  (+0x17c, +0x18c): not there, the test's pointer becomes `n`; there in
  that state, the idle one does (0x4217f6); there in another, the test's
  becomes 0, the pipe. Level 3 uses it in its `[in]` blocks, almost always as
  `Cursor_Item(<item>,0,2)`: the taking hand while the item's still to
  take. Every call asks for state 0, and an item in either list is
  never in it (had, 1, 3, 5 or 9), so the idle pointer is never changed
  this way in the game: the given pointer over an item not taken, the
  pipe over one taken. The lists and the states are the inventory's
  ([inventory.md](inventory.md#an-item)).
- **What a save keeps** is the pointers last chosen (0x47ce04 idle,
  0x47ce00 test), set by `SH_Cursor_Set` and `Cursor_Item` and by
  showing a menu, which chooses idle 0 then test 1 (0x4277b0, as
  [menus.md](menus.md#one-panel-over-another) lists): a save made by the
  notebook keeps 0 and 1. Seen in a save of the original's.
- **The scripts** change the test's pointer as the pointer comes over a
  hot spot and leaves it: its `[in]` sets 2, 3 or 4, or 0 when there's
  nothing to do there, its `[out]` 1 again. Of the 1,007 calls with
  `_ON_TEST`, 576 set 1, 190 set 0, 98 set 3, 84 set 2 and 59 set 4.

### A sprite beside the pointer

- **`SH_Sprite_Cursor(sprite, dx, dy, a, b, c, rate)`** (0x412fa0):
  `sprite` is one of `Sprite_Load`'s, looked up by its name in upper
  case among 256 (+0xa5b4, 0x43df80); the pointer carries it, its middle
  `dx`, `dy` window pixels from the pointer (0x44bdc0), rounded to whole
  ones. Of the rest only `b` is read, as the first frame (0x44be10, with
  0 for the last, 0 and 25 frames a second); `a`, `c` and the script's
  rate are read and dropped. Level 3 carries the chair, `(20,-50)`, and
  the sphinxes' heads `sh1` to `sh4`, `(60,60)`, `b` always 0. So a
  carried sprite with frames would run on from `b` and, past frame 0,
  go back to 0: it shows frame 0. Every sprite the scripts carry has one
  frame (the torches alone are loaded with more), and none is given a
  hot point (`Sprite_Load` takes one only with five arguments; the
  scripts give two or three), so each is drawn by its middle.
- **`SH_Sprite_Cursor()`**, with nothing, drops it: no sprite, and its
  record, the sprite, place and frame a save keeps (0x47ce08 to
  0x47ce14), all 0 (0x4130b3).
- **A panel shown, or the one left when one is taken away**, lets it go
  the same way if it's the general menu, loading, saving, the letters
  or the notebook (3, 5, 6, 8, 9; 0x40c51c, 0x40c62e); any other carries
  the item in the hand, its record that item's sprite at 50, 50 and its
  frame, or with none takes the sprite off and keeps the record
  (0x422180). So a save made from the menus keeps none carried; seen in
  level 4's saves of the original's.
- **In the room, every frame**, the frame (panel 2) and its button alone
  (panel 1) put back the scripts' pointers and the sprite carried from
  that record (0x427f0c, 0x42835c, by 0x40e030), before their buttons:
  so the inventory's idle hand, chosen there with an item in the hand,
  is the scripts' again once the inventory is closed. Seen running:
  after level 4's letters' board the original showed the pipe.
- **It's drawn last**, after the pointer, at the pointer's angles turned
  into the window, plus its offset, less its middle sized as the pointer
  is (0x44c230); the offset isn't sized with the window. Seen running:
  level 3's hammer in the same place against the hand pointer in the
  original and in Reluva.
- **`Sprite_Cursor` and `Sprite_Cursor_Mode`** (0x448140, 0x447c20),
  without the `SH_`, aren't called by any script.

### Where it's drawn

- **By the mode** (0x43d51e): in modes 1 and 2 the pointer is a picture
  placed by the pointer's angles (the renderer's +0x7c and +0x80), so it
  lands where the pointer is in the window; in mode 3, one placed in the
  window, at (320, 240), the middle (+0x94, +0x98); in mode 0 none.
- **Drawn last**, over everything else (0x44c003), the hot point at the
  place: the hot point sized by the window's width over 640 and height
  over 480 (0x4767fc, 0x4767f8; 0x44c040). The software drawer draws the
  picture itself at its own size (0x442640, 0x442ab0); the window is 640
  x 480, so neither is changed.
- **Blended** as the sprites and the messages are, by the slot's blend,
  0 for all as no script changes it (0x44bb80, 0x44aef8): where the
  alpha is 0 the screen is left, where it's 255 the picture's colour
  copied, else each 5-6-5 channel is the picture's times the alpha,
  over 256, plus the screen's times 255 less it, over 256 (0x442c80).
  Cut down twice, a part-clear pixel comes out a little darker than
  either: half clear over its own colour, a step less.

## In Reluva

`src/engines/phoenixvr/game/pointers.cpp`: `Pointers` holds the 64 and
the two chosen, picks the one shown (`Cursor_Item`'s choice too,
given the item's state), and the sprite carried; `loadCursors` is
`Load_Cursors` and `loadCursor` `Cursor_Load`; `pointerPlace`,
`drawPointer` and `drawCarried` place and draw them, blended by their
alpha as the game's software drawer does, on 5-6-5's channels (8-bit ones
in 24-bit colour, [colour.md](colour.md)), with `drawPicture`, which draws the sprites too
([sprites.md](sprites.md)); a sprite under the pointer shows the
hot-spot pointer as a hot spot does. `Look::setFollowSensitivity` is `Cursor_Set_Speed`. The data viewer draws it looking round a panorama,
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
  five with their hot points, a level's own and their numbers' range,
  `Cursor_Item`'s three outcomes, carrying and dropping a sprite, the
  drawing's place, size and blend, the carried sprite's offset, and the
  place by mode, and the blend, a half-clear pixel over its own colour
  a step darker. In Reluva's window, level 1's hall with the pipe over
  it. Level 5's two pictures drawn large: their tips at
  (3, 3).

## Open questions

None.

# The Mystery of the Mummy: colour

> **Status:** partial · **Code:** `src/engines/phoenixvr/render/colour.cpp`, `src/engines/phoenixvr/formats/vr.cpp`, `src/engines/phoenixvr/render/panorama.cpp`, `src/engines/phoenixvr/game/pointers.cpp` · **Checked against:** game.exe's code, its decoders run under emulation on every picture of the English release; game.exe itself run in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

`game.exe` draws in the display's 16-bit colour: everything it reads is
taken to 5-6-5 (or 5-5-5, on a display of 15 bits) as it's read, with
error diffusion, and everything it draws is put together in those bits.
So its pictures carry a dither's fine grain, and its gradients small
steps. Reluva does the same, for a 5-6-5 display; or, by a setting, keeps
the pictures' own 24 bits.

## How it works

- **The display's depth** decides each converter: 15 bits (format 0xf,
  the renderer's +0x38) takes the 5-5-5 ones, anything else the 5-6-5
  (0x4462ba, 0x4464b2, 0x44b92c, 0x45755b). Which a player's display had
  is theirs; 5-6-5 is the usual 16-bit mode *(inferred)*.
- **The pictures** (`.vr`): each 8 rows of blocks from their 16.16
  colour, half of each pixel's error to the right and half down, the
  error going on down the whole picture; an animation's frames by their
  own decoder's colour and a dither of each block alone, Floyd and
  Steinberg's ([vr.md](../formats/vr.md#colour)).
- **The TGAs** (0x44b8d5, through 0x458630 for 5-6-5 and 0x458180 for
  5-5-5): read top row first (0x457b70, 0x457c70), each channel in
  16.16, then every row but the last dithered, by turns left to right
  and right to left, by Floyd and Steinberg's weights: 7/16 to the next
  pixel, 3/16 below behind, 5/16 below and 1/16 below ahead. A row's
  last pixel in its direction of travel isn't dithered, and the first
  one's errors behind it go to the end of the row above or its own (the
  channels are one array). Each pixel dithered is kept to 0..255 and its
  error is from its *nearest* level: its top 5 or 6 bits, one up when the
  bits below are half a step or more, kept to the top level (0x458030).
  Last, every pixel is taken to its nearest level the same way (0x4580d0).
  A 32-bit picture's alpha is kept beside it, a byte a pixel (0x44b96f).
- **The pictures with text**, a message, a tip, a box that asks, the
  notebook's page and the held item's name, are put together in 8-bit
  channels from their files' own colours, written as a TGA in Windows'
  temporary folder and read back as a sprite (0x405c70, 0x436620), so
  the TGA's reduce comes after the text is written.
- **The movies** are 5-6-5 as they're decoded
  ([fourxm.md](../../../../../common/video/fourxm.md)).
- **The blend** (0x442c80): alpha 0 leaves the screen, 255 copies the
  picture, else each 5-6-5 channel is the picture's times the alpha over
  256 plus the screen's times 255 less it over 256
  ([pointers.md](pointers.md#where-its-drawn)).
- **The filter** halves a picture drawn twice the size in 5-6-5's
  channels ([panorama.md](panorama.md#the-filter)).

## In Reluva

`src/engines/phoenixvr/render/colour.cpp`: `reduceTga` is 0x458630,
`decodePicture` reads a TGA and reduces it, `blendPixel` is the blend,
and `store565` keeps a 5-6-5 colour in an RGBA pixel, each channel's top
bits repeated into its low ones, as a display shows it. `decodeVrPicture`
and `applyVrFrame` dither the pictures and frames, `drawPanorama`'s
filter halves in 5-6-5, and `Game::setColour` gives the depth to the
parts that read and draw.

The launcher's **Colours** setting (`colour`): **16-bit, as the game**,
the default, is all of the above for a 5-6-5 display; **24-bit** keeps
each picture's own colours, the frames' by their own formulas, and
blends and filters on 8-bit channels. The 5-5-5 converters aren't
followed ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#not-yet-as-the-original)).
The pictures with text are put together from their files' own colours and
then reduced as the game reads them back (`reduceAsWritten`,
`src/engines/phoenixvr/game/messages.cpp`).

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump, at
  the addresses given ([research/game-exe.md](../research/game-exe.md#colour)).
- **How it was checked:** `game.exe`'s own converters run under emulation
  (unicorn, the allocator stood in for) against Reluva's: the picture
  decoders (0x452020, 0x453b90) and the frames' (0x457450) on all 266
  `.vr` files of the English release and their 1,559 frames, and 0x458630
  on all 429 `.tga` files, each read top row first: every pixel the same
  5-6-5 colour. The panorama drawer run the same way (0x4410b0) on level
  1's `warpab.vr` at random views, its filter on and off: the same at
  every pixel but the filter's last row. The unit tests
  (`phoenixvr.unit.colour`, `phoenixvr.unit.vr`, `phoenixvr.unit.panorama`,
  `phoenixvr.unit.pointers`): the 5-6-5 levels, the rounding, the dithers
  mixing two levels, the blend on 5-6-5's channels. `game.exe` run in
  Reluva's x86 emulator ([research/running.md](../research/running.md)):
  the general menu's box to leave the same as Reluva's at every pixel,
  in 5-6-5; level 1's first message the same but for the pointer; the
  main menu's "Options" tip, its box and its letters over the button,
  the same at every pixel, in 5-6-5.

## Open questions

None.

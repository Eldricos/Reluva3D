# The Mystery of the Mummy: pictures (`.tga`) and sounds (`.wav`)

> **Status:** decoded · **Code:** `src/image/image.cpp`, `src/audio/wav.cpp` · **Checked on:** the English release's 429 `.tga` and 365 `.wav` files · **Confidence:** layout confirmed for every file of the release; behaviour from the code

## Overview

Besides its own pictures (`.vr`) the game uses Targa files for what is
drawn over them: the menus' buttons and sliders, the pointers, the
fonts (`Courier8_14.tga`, `Courier9_17.tga`), the letters and notes,
the inventory's things and the levels' sprites. Its sounds and music
are WAV files.

## Layout

- **Targa:** all uncompressed true colour (image type 2, no colour
  map), standard Targa:
  - 32-bit with 8 bits of alpha: 345 from the bottom row up, 2 from the
    top down;
  - 32-bit with no alpha bits declared: 51, from the top down, though
    their fourth bytes hold an alpha all the same (0 to 255);
  - 24-bit: 13 from the bottom up, 18 from the top down.
- **WAV:** all PCM (format 1):

  | Channels | Rate | Bits | Files |
  |---|---|---|---|
  | mono | 22,050 | 16 | 258 |
  | mono | 22,050 | 8 | 62 |
  | mono | 44,100 | 16 | 31 |
  | stereo | 22,050 | 16 | 8 |
  | mono | 16,000 | 8 | 2 |
  | stereo | 44,100 | 16 | 2 |
  | stereo | 22,050 | 8 | 1 |
  | mono | 44,100 | 8 | 1 |

## Behaviour

`game.exe` takes each picture to the display's 16-bit colour as it reads
it, with error diffusion ([colour.md](../systems/colour.md)).

- **Depth:** the reader goes by the bits per pixel alone, 16, 24 or 32
  (0x44b8d5); the descriptor's alpha bits are never read.
- **Alpha:** a 32-bit picture keeps its fourth byte as each pixel's
  alpha (0x44b96f), so the 51 with no alpha declared are drawn with it
  like the rest.
- **Rows:** the only other header field the row reader looks at is the
  descriptor's top-down bit (0x20); without it the rows are read bottom
  up (0x457b70).

How the pictures are drawn is in [sprites.md](../systems/sprites.md)
and [menus.md](../systems/menus.md), how the sounds are played in
[sound.md](../systems/sound.md).

## In Reluva

The shared readers decode both: `image::decode` the pictures (through
stb_image), `audio::decodeWav` the sounds. stb_image, as the game,
keeps a 32-bit picture's fourth byte whatever alpha bits its header
declares. `reluva-tool phoenixvr
files-check <game folder>` reads every one.

## Sources and checks

- **Where the facts come from:** the files' own headers, counted over
  the whole release *(confirmed)*; how `game.exe` reads them, from its
  code (0x44b8d5, 0x44b96f, 0x457b70), not seen running.
- **How it was checked:** `files-check` on the English release: 429
  pictures and 365 sounds, none failed.

## Open questions

None.

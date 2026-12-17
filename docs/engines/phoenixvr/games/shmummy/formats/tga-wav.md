# The Mystery of the Mummy: pictures (`.tga`) and sounds (`.wav`)

> **Status:** decoded · **Code:** `src/image/image.cpp`, `src/audio/wav.cpp` · **Checked on:** the English release's 429 `.tga` and 365 `.wav` files · **Confidence:** confirmed for every file of the release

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
it, with error diffusion ([colour.md](../systems/colour.md)). How it
draws the pictures (which colour is see-through in the 32-bit files with
no alpha declared, how the fonts' glyphs are laid out) and plays the
sounds is for the interpreter ([PLAN.md](../PLAN.md), phase 7).

## In Reluva

The shared readers decode both: `image::decode` the pictures (through
stb_image), `audio::decodeWav` the sounds. `reluva-tool phoenixvr
files-check <game folder>` reads every one.

## Sources and checks

- **Where the facts come from:** the files' own headers, counted over
  the whole release *(confirmed)*.
- **How it was checked:** `files-check` on the English release: 429
  pictures and 365 sounds, none failed.

## Open questions

- The 51 32-bit pictures with no alpha declared: whether the game uses
  their fourth byte as alpha, as its values suggest.

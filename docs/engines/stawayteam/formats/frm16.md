# Star Trek: Away Team: pictures (`.frm16`)

> **Status:** decoded · **Code:** `src/engines/stawayteam/formats/frame.cpp` · **Checked on:** the US English retail `DATA.dat`: all 671 frames, every row decoding to the frame's width (November 2026) · **Confidence:** header from the code; the blocks' coding confirmed unless marked

## Overview

The game's pictures, 16 bits a pixel: the interface's screens and
buttons, portraits and icons, the maps' textures, the minimaps. In
`DATA.dat`, 672 files under `Cache/` end `.frm16`; 671 are frames, the
other ([below](#a-file-that-isnt-one)) isn't. The same frame format is
inside the sequences (`.seq16`) and models (`.mdl16`), a frame each.

| Kind | Flags | Files |
|---|---|---|
| Raw pixels: the textures (`Cache/Textures/`), 128x128 | `0x20` | 171 |
| Run-length coded, every pixel opaque or not drawn | `0x2024` | 203 |
| Run-length coded, with blended pixels | `0x2024` | 297 |

## Layout

A header, then up to three blocks, each followed by a table of where
its rows start.

### The header

In `Star Trek.exe`: `0x4b3a30`, reading 28 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | `0x2e`; the game refuses a file without it |
| 1 | 1 | Bits a pixel: 16 |
| 2 | 2 | Origin x, signed: the point in the frame that goes where it's drawn (the game keeps it negated, `0x4b3a77`) *(inferred)* |
| 4 | 2 | Origin y, signed |
| 6 | 2 | Width |
| 8 | 2 | Height |
| 10 | 2 | Never written: the game's writer fills the rest of the header and leaves these two bytes as they were on its stack (`0x4b3d20`), so they're whatever the tool that saved the file had there, 36 values over the 672 files, the same within a folder (2,257 for every `War Room` texture); the loader doesn't read them (`0x4b3a30`) |
| 12 | 4 | Flags (below): `0x20` raw, `0x2024` run-length coded |
| 16 | 4 | Block 0's size: the pixels drawn whole |
| 20 | 4 | Block 1's size: the blended pixels' alpha, or 0 |
| 24 | 4 | Block 2's size: the blended pixels, or 0 |

The game reads no block over 4 MB (`0x4b3ae3`).

The flags (kept at the frame's `+0x28`):

| Bits | Meaning |
|---|---|
| `0xf0` | The depth: `0x10` 8, `0x20` 16, `0x40` 24, `0x80` 32 bits a pixel (`0x4b48d0`, which the writer puts in byte 1) |
| `0x07` | The coding: 0 raw; `0x4` run-length coded with blocks 1 and 2 (`0x4b5290`); `0x1` and `0x2` two others, in no file (`0x4b4d49`, `0x4b5151`). With one, block 0 begins with its own size (`0x4b3d58`) |
| `0x2000` | Set with a coding by the game's own coder (`0x4b9c8e`) and kept when a frame's made again (`0x4b9cab`): a coded picture. Nothing found draws differently by it; 203 of the 500 `0x2024` frames have no blended pixels |
| `0x4000` | The game's own while it runs, cleared on loading (`0x4b3ecc`, `0x4b40fb`, `0x4b5330`); in no file |

`Levels/Mission 16/16 Borg Rescue.frm16` isn't a frame: it begins
`FRAME\0` and has no `0x2e`, and the game refuses it.

### The blocks

After the header, each block that isn't empty, in order: its bytes,
then `height` 32-bit numbers, where each row starts in it. A row ends
where the next starts; the last at the block's end.

- **Raw** (block 0 of the textures): the block is `width` x `height`
  pixels, 2 bytes each, and its rows' starts count pixels, not bytes:
  0, `width`, twice `width`, in all 171. A saved game whose picture
  counted them in bytes crashed the program as it was chosen in the
  load screen, so the program reads them *(inferred)*.
- **Run-length coded:** the block's first 4 bytes are its own size, so
  the first row starts at 4.

Each pixel is RGB 5:6:5, little-endian: red in bits 11-15, green in 5-10,
blue in 0-4. Bit 15 is set in 3.5% of the pixels, which RGB 5:5:5 never
sets, and the pictures look right so.

### Run-length coding

Blocks 0 and 2, a row at a time, a byte saying what follows:

| Byte | Meaning |
|---|---|
| `1nnnnnnn` | Skip `n` pixels: not drawn by this block |
| `01nnnnnn` | `n` pixels follow, 2 bytes each |
| `00nnnnnn` | One pixel follows, 2 bytes, for `n` pixels |

Every row of the 671 frames comes to its width exactly. A count of 0
happens: 14 literal and 4 skip codes with nothing in them.

### Blended pixels

Block 0 has the pixels drawn whole; block 2, those blended with what's
behind them (anti-aliased edges, shadows, see-through panels). They
never overlap: 898,430 pixels are block 2's, none of them also block
0's. Block 1 has a byte for each colour of block 2, in the same order,
row by row: one for each pixel that follows a `01` code, one for the
pixels of a `00` code together. Its rows' starts are in its own table.
The byte is the pixel's alpha: drawing a run (`0x44ff94`), the game
takes its byte and its colour and moves each pixel behind toward the
colour by it, in 16 bits, a quarter of the byte 64ths of the way in
green and half that 32nds in red and blue, rounded down (`0x45e140`,
from the table at `0x639c88`, one routine for each run length): 255 is
all but opaque (63 64ths, 31 32nds), 0 leaves what's behind. All 297 frames with block 2 have block 1, and the other way
round.

### A file that isn't one

`Levels/Mission 16/16 Borg Rescue.frm16` starts `FRAME` (`46 52 41 4d
45 00`), which the game's loader refuses. Nothing names it: the mission's
map uses `Cache/Levels/Mission 16/16 Borg Rescue map.frm16`.

## Behaviour

The game picks a frame's file by the screen's depth (`0x4b3ef7`):
`.frm` for 8 bits, `.frm16`, `.frm24` or `.frm32`. Only `.frm16` files
are in `DATA.dat`.

## In Reluva

- **Reading:** `readFrame` into a `Frame`: its size, origin and flags,
  and every pixel's colour and alpha, the blocks merged, a blended
  pixel's 255 kept at 254 as the blend takes it; `frameImage` makes it
  an RGBA picture.
- **Drawing:** `blit16` (`ui/blend.cpp`) blends each pixel as the
  program does, in 16 bits by its alpha's 64ths and 32nds rounded down
  (`blend16`); a picture faded as a whole is blended in 8 bits a
  channel, as how the program fades one isn't traced.
- **The data viewer:** its Pictures page shows every frame
  ([README.md](../README.md#using-it) has the keys).
- **Commands:** `reluva-tool stawayteam frame-check` decodes every
  frame in `DATA.dat`; `reluva-tool stawayteam frame-png` writes them
  out as PNG files.

## Sources and checks

- **Where the facts come from:** the loader in `Star Trek.exe`, found
  through its `.frm16` string and disassembled with `objdump`, for the
  header; the 671 frames in the retail `DATA.dat`, for the blocks' coding:
  their sizes added up to each file's, the row tables' starts, and the
  codes worked out from rows by hand, then tried on every row.
- **How it was checked:** `reluva-tool stawayteam frame-check` decodes
  all 671, each to its file's end; pictures written out with `frame-png`
  and looked at (portraits, minimaps, textures, buttons), matching a
  first decoder written apart from Reluva's pixel for pixel; unit tests
  (`stawayteam.unit.formats`) on frames made in the test: raw, each kind
  of code, blended pixels with their alpha, and damaged ones.

## Open questions

- **A picture faded as a whole** (a window's fade, a figure's dissolve):
  whether the program blends it in 16 bits as it does a blended pixel;
  Reluva blends it in 8 bits a channel.

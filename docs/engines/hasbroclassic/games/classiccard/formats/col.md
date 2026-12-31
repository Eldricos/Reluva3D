# Parker Brothers Classic Card Games: the palette (`Classic.col`)

> **Status:** decoded · **Code:** `src/engines/hasbroclassic/formats/pictures.cpp` · **Checked on:** the English CD's one file, `Data/Classic.col`, and the program's screen (December 2026) · **Confidence:** confirmed

## Overview

The game's one palette, 256 colours, for every [picture](obj.md). The
movies bring their own.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | The file's size: 776 |
| 0x04 | 2 | 0xb123 |
| 0x06 | 2 | 0 |
| 0x08 | 768 | 256 colours: red, green and blue, 0 to 255 each |

The layout is that of Autodesk Animator Pro's `.COL` files *(inferred)*.
The first ten colours and the last ten are the twenty Windows keeps for
itself on a screen of 256.

## In Reluva

`readPalette` takes the 256 colours; a file that's short, or without its
0xb123, is refused.

## Sources and checks

- **Where the facts come from:** the file itself. With no palette the
  program stops: *Unable to Load Game Palette Classic.col*.
- **How it was checked:** pictures drawn with these colours matched the
  running program's screen exactly
  ([obj.md](obj.md#sources-and-checks)).

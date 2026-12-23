# Video for Windows' codecs

## What it is

`src/emulation/x86/video_codecs.cpp` (`x86::VideoCodecs`): MSVFW32's
decompressors, for programs in the [x86 emulator](README.md) that read
their movies by themselves and ask Windows only to decompress each frame.
An engine makes one, before the program is loaded, for a game that does.

## What Reluva supports

- **The codecs** [Reluva's AVI reader](../video/avi.md) has: Cinepak,
  Microsoft Video 1, RLE, and pictures that aren't compressed. Others can't
  be opened, nor any for compressing.
- **The calls:** `ICOpen`, `ICLocate`, `ICClose`, `ICInfo` (by name),
  `ICGetInfo`, `ICGetDisplayFormat`, `ICDecompress`, and `ICSendMessage`
  with the messages for a format, a query, the start and end, a frame, and
  their `Ex` forms, which stretch a part of the picture to a part of
  another.
- **What it writes:** 16, 24 and 32 bits, by masks too, bottom up or top
  down; and 8 bits for a movie that has them, its own indices.
- **Frames left out:** one the program won't show (`ICDECOMPRESS_HURRYUP`)
  is decoded and not written; an empty one (`ICDECOMPRESS_NULLFRAME`)
  writes the last again.
- **`DrawDib`:** `DrawDibDraw` takes compressed pictures, decoded and then
  drawn as [others](windows.md) are, with `DDF_UPDATE` and `DDF_DONTDRAW`;
  `DrawDibBegin`, `DrawDibEnd`, `DrawDibStart`, `DrawDibStop` and
  `DrawDibRealize`.
- **Not supported:** `AVIFile`'s functions, drawing by a codec (`ICDraw`),
  codecs the program installs, and movies of 24 bits brought down to 8.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of the video
  compression manager and DrawDib; the numbers from its `windows-sys`
  bindings.
- `testVideoCodecs` (`common.unit.windows_more`) decodes a frame of Video 1
  to 24 and 32 bits, and one of RLE to 8 bits, to part of a bigger picture
  and by DrawDib; and gives bad pointers, formats and handles.
- That a codec asked for its best format answers 24 bits, or a movie's own
  8, is a choice of ours: each codec had its own.
- **Confidence:** published unless marked.

## Used by

- No engine yet.

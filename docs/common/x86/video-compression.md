# Video for Windows' codecs

## What it is

The Installable Compression Manager and `DrawDib` of `MSVFW32.dll`, for
programs that decode a film's frames themselves rather than have a
[movie window](mciwnd.md) or [MCI](mci.md) play it. In
`src/emulation/x86/video_compression.{h,cpp}`
(`reluva::x86::VideoCompression`), on the
[frame decoder](../video/frame-decoder.md); the `BITMAPINFO`s it's passed
are read and drawn into by `src/emulation/x86/dib.{h,cpp}`.

## What Reluva supports

- **Codecs, for decoding:** Cinepak (`cvid`), Microsoft Video 1 (`msvc`,
  `cram`), Microsoft RLE in 8 bits (`mrle`) and Indeo 5 (`iv50`), by codes
  in either case. `ICInfo` counts them, then the program's own.
- **`ICOpen`, `ICLocate`, `ICClose`, `ICGetInfo`, `ICSendMessage`,
  `ICDecompress`, `ICImageDecompress`, `ICGetDisplayFormat`**, with the
  messages `ICM_GETINFO`, `ICM_DECOMPRESS_*` and `ICM_DECOMPRESSEX_*`.
- **Pictures** in 8, 16, 24 or 32 bits, with their own masks, the bottom
  or the top row first; in 8 bits, in the colours of the output's table.
  The `EX` messages draw a part over a part, stretched. A film of 8 bits
  is given in 8 unless asked otherwise, and any other in 24.
- **A program's own codecs:** `ICInstall` with a function, and
  `ICOpenFunction`: its `DriverProc` is sent every message. One installed
  is asked before Reluva's.
- **`DrawDib`**, each function: compressed pictures and uncompressed
  ones, stretched, a part of one measured from its top left; decoded
  without being drawn (`DDF_DONTDRAW`), and drawn again
  (`DDF_UPDATE`). Drawing takes no time that `DrawDibTime` could show.
- **Not handled:** compressing (`ICCompress`, the `ICSeqCompress`
  functions and `ICCompressorChoose` fail, as with no compressor there),
  a codec's own drawing (`ICDraw`, `ICM_DRAW_*`), sound codecs' types,
  drivers installed as files, and the codecs the
  [frame decoder](../video/frame-decoder.md) hasn't.
- LEGO Chess draws its films' frames with `DrawDibDraw`. Birth of the Federation's films are played
  with `ICLocate`, `ICDecompress` and `ICSendMessage`
  ([executable.md](../../engines/botf/formats/executable.md)).

## How it works

A codec keeps its picture from frame to frame, as frames that aren't key
ones need. Beginning again in the same format goes on with it; another
format starts afresh. A frame to hurry past is decoded, not written.

`DrawDibDraw` hands an uncompressed picture to `StretchDIBits`, and draws a
compressed one from a buffer of 32 bits, which `DrawDibGetBuffer` gives.
Given no bits, it takes them from after the header and its colours, as a
frame from `AVIStreamGetFrame` has them *(confirmed: LEGO Chess'
`KLIB_Software_PlugIn.dll` draws its films so, at 0x10001f7f)*.

## Sources and checks

- **Where the facts come from:** the structures and numbers are the
  Windows SDK's header's, `vfw.h`; what each function and message does,
  and that a source part of `DrawDibDraw` starts at the upper left, is
  Microsoft's
  [Video for Windows documentation](https://learn.microsoft.com/en-us/windows/win32/multimedia/video-for-windows).
  - That decoding works without a begin message is Reluva's leniency:
    the documentation calls it an error.
  - The palette given for a film of more than 8 bits,
    [WinG's halftone](wing.md), is Reluva's choice *(inferred)*.
  - The order of a program's codec's life (loaded, enabled, opened, and
    back) is an installable driver's *(inferred)*.
- `common.unit.video_compression` decodes a Microsoft Video 1 film as
  Birth of the Federation would, into each kind of picture, runs a codec
  of the program's own, and draws with `DrawDib`.
- **Confidence:** published unless marked.

## Used by

- [LEGO Chess](../../engines/legochess/README.md), for its films.
- Any program hosted with [all the libraries](media-libraries.md).

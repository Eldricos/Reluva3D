# The frame decoder

## What it is

`src/video/frame_decoder.{h,cpp}` (`reluva::video::FrameDecoder`) decodes a
film's frames one after another in whichever codec they're in, chosen as
Video for Windows describes a film: its stream's handler and its
`BITMAPINFO`. It's for whoever gets frames without an AVI file to read, as
the [x86 emulator](../x86/README.md)'s programs do.

## What Reluva supports

- [Cinepak](cinepak.md), [Microsoft Video 1](msvideo1.md) in 8 and 16
  bits, and [Indeo 5](indeo5.md), by their own decoders. Video 1's colours
  are [to the bit](msvideo1.md#what-reluva-supports) what Windows' codec gave.
- Microsoft RLE in 8 bits (`BI_RLE8`, or `MRLE`), and uncompressed
  pictures of 8, 16, 24 and 32 bits, with their own masks or the usual
  ones, the bottom row first or the top one.
- Codes in either case, in the header's compression or, failing that, the
  handler.
- **Not handled:** Indeo 3 and 4 (`IV32`, `IV41`), Microsoft RLE in 4
  bits, YUV formats, and palette changes within a film.

## The format

Microsoft RLE, a palette's index for each pixel, from the bottom row up:

- Pairs of bytes: a count over 0, and the index that many pixels have.
- A count of 0, and then: 0, the row ends; 1, the picture ends; 2, two
  more bytes say how many pixels right and rows up to go on from; 3 or
  more, that many indices follow as they are, made up to an even count.
- What a frame passes over stays as the frame before had it.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of
  [`BITMAPINFOHEADER`](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapinfoheader)
  and of [bitmap compression](https://learn.microsoft.com/en-us/windows/win32/gdi/bitmap-compression);
  the other codecs' pages have theirs. That a frame keeps what it passes
  over is *(inferred)* from the codec having frames that aren't key ones.
- `common.unit.frame_decoder` decodes RLE frames with every code and cut
  short, each depth of uncompressed picture, and a Microsoft Video 1 film
  under each name. No film in RLE or uncompressed has been tried.
- **Confidence:** published unless marked.

## Used by

- [Video for Windows' codecs](../x86/video-compression.md), as programs
  call them, and [its files'](../x86/avi-file.md) frames.
- [MCI](../x86/mci.md)'s and [MCIWnd](../x86/mciwnd.md)'s films, and
  [DirectShow](../x86/directshow.md)'s.

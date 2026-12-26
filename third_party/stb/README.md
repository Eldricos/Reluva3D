# stb_image, stb_truetype, stb_vorbis

An image decoder, a TrueType font rasteriser and an Ogg Vorbis decoder by
Sean Barrett, <https://github.com/nothings/stb>, dual-licensed MIT or public domain (see
`LICENSE`). Only these files are included:

| File | Version | Commit | Changes |
|---|---|---|---|
| `stb_image.h` | 2.30 | `f58f558c120e9b32c217290b80bad1a0729fbb2c` | None |
| `stb_truetype.h` | 1.26 | `f58f558c120e9b32c217290b80bad1a0729fbb2c` | None |
| `stb_vorbis.c` | 1.25, with the fixes made on the `dev` branch after it | `142a31d651b375e93e1c43db82b1c9b49d59c126` | Two, below |

`stb_vorbis.c` 1.25 refuses a page whose position is over 2^50, and with
it every negative one: -1, which Ogg gives a page no packet ends on, as
the pages of a large cover picture are, and those a file cut out of
another can begin with. Such files wouldn't play.
`start_page_no_capturepattern` here refuses only what is over 2^50
either side of 0. When updating, see whether it's still needed: the unit
tests `vorbis damaged` and `vorbis cut and joined`
(`tests/common/unit.cpp`) play such files.

`setup_malloc` here gives a file's headers 64 MB at most: a damaged file of
a few kilobytes could have 256 codebooks of some 3 MB each. Files that play
need far less than that.

Reluva uses `stb_image.h`
through `src/image/image.cpp` (TGA, JPEG, PNG and BMP decoding) and for
its deflate decoder in `src/common/zip.cpp`; `stb_truetype.h` through
`src/graphics/truetype.cpp` (games' own fonts); and `stb_vorbis.c` through
`src/audio/compressed.cpp` (Ogg Vorbis files, such as CD tracks ripped to
them).

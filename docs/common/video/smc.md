# Apple Graphics

## What it is

Apple Graphics (`smc `) is QuickTime's codec for 8-bit pictures with a
palette: animations and, in QuickTime VR, hot spot pictures. Reluva decodes
it in `src/video/smc.cpp` (`reluva::smc::Decoder`).

## What Reluva supports

All of its codes. The picture comes out as palette indices;
[QuickTime's reader](quicktime.md) also shows it in the movie's palette.

## The format

- A frame is a byte of flags and its size in 24 bits, then codes. The
  picture is 4x4 blocks, left to right and top to bottom.
- **A code's** high half is what to do, the low half the count less one.
  For the codes below 0x80 whose high half is odd, the next byte is the
  count less one instead.

| Code | Blocks |
|---|---|
| 0x0n, 0x1n | skipped: kept from the frame before |
| 0x2n, 0x3n | the last block again |
| 0x4n, 0x5n | the last two blocks again: the count is of pairs |
| 0x6n, 0x7n | one colour, which follows |
| 0x8n, 0x9n | two colours, and 16 bits a block |
| 0xAn, 0xBn | four colours, and 32 bits a block |
| 0xCn, 0xDn | eight colours, and 48 bits a block |
| 0xEn | sixteen colours a block: the pixels themselves |

- **Colour lists:** 0x8n, 0xAn and 0xCn give new colours, and keep them in
  a list of 256 for their kind, round and round. 0x9n, 0xBn and 0xDn name
  a set kept, by a byte. The lists start again with each frame.
- **Eight-colour bits:** three 16-bit words, 3 bits a pixel. The first
  word's top 12 bits are the first row, the second's the second, the
  third's the third; the three words' low 4 bits, one after another, are
  the fourth.

## Sources and checks

- **Where the facts come from:** MultimediaWiki's "Apple SMC".
- **How it was checked:** `common.unit.quicktime` decodes a block of each kind made in
  code. The Crystal Key's 72 tracks with frames FFmpeg reads (273 frames,
  QuickTime VR hot spots and animations) are the same in both.
- **Confidence:** published.

## Used by

- **`ishell`**: The Crystal Key's hot spots and animations
  ([its README](../../engines/ishell/games/crystalkey/README.md)).

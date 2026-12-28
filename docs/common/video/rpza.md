# Apple Video

## What it is

Apple Video (`rpza`, "road pizza") is QuickTime 1.0's codec for 16-bit
pictures. Reluva decodes it in `src/video/rpza.cpp`
(`reluva::rpza::Decoder`).

## What Reluva supports

All of its codes. Output: RGBA32.

## The format

- A frame is the byte 0xE1 and its size in 24 bits, then codes. The
  picture is 4x4 blocks, left to right and top to bottom. Colours are 16
  bits, big-endian: 5 each of red, green and blue under a top bit of 0.
- **A code** with its top bit set has what to do in 3 bits and a count
  less one in 5:

| Code | Blocks |
|---|---|
| 0x80 to 0x9F | skipped: kept from the frame before |
| 0xA0 to 0xBF | one colour, which follows |
| 0xC0 to 0xDF | four colours, from the two that follow, and 32 bits a block |

- **With its top bit clear** it's the high half of a colour, for one
  block. If the next colour's top bit is set, the two are as for 0xC0, with
  32 bits after them; if not, 14 more colours follow: the block's 16 pixels.
- **The four colours,** from A and B: 0 is B, 1 is (11A + 21B) / 32, 2 is
  (21A + 11B) / 32, and 3 is A, for each part in its 5 bits.

## Sources and checks

- **Where the facts come from:** MultimediaWiki's "Apple RPZA".
- **How it was checked:** `common.unit.quicktime` decodes a block of each kind made in
  code. The one track on The Crystal Key's CDs (27 frames) matches
  FFmpeg's decoding, pixel for pixel.
- **Confidence:** published.

## Used by

- **`ishell`**: The Crystal Key's one film in it
  ([its README](../../engines/ishell/games/crystalkey/README.md)).

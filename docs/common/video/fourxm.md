# 4X movies (`.4xm`)

## What it is

4X Technologies' movie format, a RIFF file of type `4XMV`, made by their
"4xmovie" packer and played by their `4xm_sdk` library. Reluva decodes it
in `src/video/fourxm.cpp` (`reluva::fourxm::Decoder`).

## What Reluva supports

- **The file:** `LIST HEAD` (`HNFO` with `std_`, whose second word is the
  frame rate as a float; `TRK_` with a `VTRK` list's `vtrk` and an `STRK`
  list's `strk`), then `LIST MOVI`, one `LIST FRAM` per frame. Every
  chunk in a frame starts with its track's number (0 in every file seen).
  A chunk's data is padded to an even size.
- **`vtrk`** (68 bytes): the width at byte 28, the height at 32.
- **`strk`** (40 bytes): the track's number at byte 0, which its `snd_`
  chunks start with; the sound's kind at byte 4 (0 PCM, 1 4X's ADPCM),
  channels at 28, rate at 32, bits at 36. `open()` takes which of the
  sound tracks to hear, in the header's order, as The Mystery of the
  Mummy's player chooses one (its `game.exe`, 0x461ab0, 0x461d00).
- **Pictures:** 16-bit, RGB 5-6-5, kept as the game's decoder makes them;
  `toSurface()` widens them to RGBA8888.
  - **`ifrm`** (an intra frame): a u32 size and that many bytes of
    coefficient bits (MSB first); two u32s the decoder doesn't use; then
    the blocks' symbols, Huffman-coded. The code table is as in Phoenix VR's
    pictures ([vr.md](../../engines/phoenixvr/games/shmummy/formats/vr.md)):
    counts for runs of symbols, ended by a first symbol of 0, then padded
    to 4 bytes, symbol 256 ending the stream. Only the codes' bits differ:
    MSB first in little-endian 32-bit words. The picture is in 16x16
    macroblocks, left to right, top to bottom, each of six 8x8 blocks:
    four luma (top left, top right, bottom left, bottom right), then U and
    V at half size. A block is JPEG's symbols: a DC size, then run/size
    pairs (0 ends the block, 0xF0 is 16 zeros), values JPEG's way. **One
    DC prediction runs through every block of the frame**, luma and colour
    alike, and wraps at 16 bits. Each coefficient is multiplied by one fixed
    table, the same for every block. Then an AAN inverse transform in 16.16
    fixed point, columns then rows; its products wrap at 32 bits and each
    is shifted right (`sar`) on its own; the rows' results are shifted 6.
    Luma gets 128 added. Then to 5-6-5 **with no clamping**: red's 5 bits
    from (Y + V) & 0xF8, green's from (Y − (U + V) / 2) & 0x1FFC, blue from
    (Y + 2U) / 8, added together at their places so that an overflow runs
    into the next colour's bits.
  - **`pfrm`** (a predicted frame): five u32s, of which the third is the
    bits' size and the fourth the 16-bit words' size; then the bits (MSB
    first in 32-bit words), the words, and the move bytes to the end. The
    picture is in 8x8 blocks, left to right, top to bottom; each block reads
    bits for its way:
    - `0`: copy from the frame before, moved by the move byte's offset;
    - `10`: split into top and bottom halves (not for blocks one pixel
      high);
    - `110` (or `10` with no split above): split into left and right
      halves (not for blocks one pixel wide);
    - then `0`: skip: the block keeps what is in the buffer, the frame
      before last;
    - then `0`: copy with a move, plus a 16-bit word added to every pixel.
      Pixels are added in pairs as one 32-bit word, so the left one's
      carry runs into the right one's; a one-pixel-wide block adds alone;
    - then fill with a word's colour.
    A block of two pixels (2x1 or 1x2) doesn't split; after the copy and
    add, `0` fills it with one colour and `1` gives each pixel its own word.
    The 256 moves: every (dx, dy) from −32 to 31, sorted by dx² + dy², then
    dy, then dx; the game keeps every exp(i × 0.0213279) − 1th of them,
    skipping repeats, until it has 256. The table of which is in
    `kMotionPicks`, so no platform's `exp()` can move one. A move that
    leaves the picture is an error (none of the game's do); one past the
    right edge comes back on the next row, as the game's does.
  - **`cfrm`** (a predicted frame in pieces): the frame it's for, the
    whole's size, then a piece. Pieces come in earlier frames; the frame
    is decoded when a piece comes in the frame it's for, numbered from 0.
- **Sound:** `snd_` holds the size once decoded, in bytes, then the data.
  4X's ADPCM is IMA's steps and index moves, with these differences:
  - **Mono:** the first sample (u16), the index (s16), then nibbles, low
    first, in little-endian 32-bit words.
  - **Stereo:** both first samples, both indices, all the left channel's
    nibbles, then the right's from the next whole word.
  - **The step:** a nibble's difference is (step / 2 + (n & 7) × step) / 8,
    negated for nibbles 8 to 15, and the sample wraps at 16 bits rather
    than being clamped.
  - **Not handled:** kind 2, which the library decodes another way. No
    game file seen uses it.

## Sources and checks

- **Where the facts come from:** The Mystery of the Mummy's `game.exe`,
  which links the 4xm SDK, read by its addresses
  ([game-exe.md](../../engines/phoenixvr/games/shmummy/research/game-exe.md#movies-4xm)).
  The predicted frames' decoder isn't in its code: the game copies it from
  its data (0x48637c) and patches in the picture's size at load. It was
  read from such a copy. MultimediaWiki's page on the container gave the
  chunks' names. FFmpeg's decoder was not read.
- **How it was checked:** `game.exe`'s own decoders ran under the Unicorn
  emulator (`tools/phoenixvr-re/`) on every movie of the game, and their
  pictures were compared with Reluva's: every frame of every movie the
  same to the bit. Its sound code did the same for the sound
  ([TESTING.md](../../engines/phoenixvr/games/shmummy/TESTING.md)).
  `common.unit.fourxm` checks the pieces on data built in the test, with
  values from the emulated code.
- **Confidence:** confirmed, for everything the game's files use. Sound
  of kind 0 (PCM) is read from the code alone, not traced: no file has
  it.

## Used by

- **`phoenixvr`**: The Mystery of the Mummy's 36 movies (the logos, the
  intro, the cut scenes and the deaths)
  ([formats/4xm.md](../../engines/phoenixvr/games/shmummy/formats/4xm.md)).

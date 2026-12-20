# Scooby-Doo! Jinx at the Sphinx: EPAC, the sounds' codec

> **Status:** decoded · **Code:** `src/engines/scoobydoo/formats/epac.cpp` · **Checked on:** every EPAC sound in `HD.MMA` and `Mummy.MMA` decoded, and thirteen of them, speech and music, matched within 1 of the game's own decoder (December 2026) · **Confidence:** confirmed unless marked

## Overview

EPAC is the codec of all the game's speech and music: 1,676 of the 1,812
sounds ([the sounds' entries](mma.md#the-entries)). It is a
transform coder, built into `Scooby.exe` (`UUEPAC::DecompressFromBufferedInput`,
by its run-time type name), from `0x45f270` to `0x464fb4`. Each block
codes 1,024 samples a channel as frequencies: a modified discrete cosine
transform of 2,048 points, or eight of 256 where the sound changes
fast. The frequencies are cut into bands, each with a scale factor and
a book of Huffman codes, much as in MPEG-4 AAC; the long block's 49
bands and the short one's 14 end where AAC's published tables have
them end at 48,000 a second *(inferred)*. The codes, the
books and the transform's details are its own.

The game opens a decoder for each sound (`0x4289b0`, calling the setup
at `0x45f270`, with the rate and the channels) and gives it a block at a
time (`0x428b60`, calling `0x45f470`), always with flag 2, which leaves
out a step after the parsing (`0x460d50`). The rate comes from the
sound's flags: the game makes a word of them (`0x41b2a0`), the rate in
11,025s a second in its low three bits, 8 for 16-bit samples and 16 for
two channels. The sound's player turns it back into a code
(`0x41b581`), and the setup's caller into samples a second: code 0 is
11,025, 1 is 22,050, else 44,100 (`0x4289f3`). The setup takes 44,100,
32,000, 22,050, 16,000, 11,025 or 8,000 a second, and refuses any other
(`0x45f2c4`). Run to its Sign In screen and a saved game's scene, the
game set up its four sounds' decoders, speech and music, mono and two
channels, at code 1, 22,050 a second *(confirmed)*.

## Layout

A block is read a bit at a time, highest bit first (`0x463840`), past
its end as zeros. A block of no bytes is silence, and the decoder's
state stays as it was (`0x45f71a`).

### A block's header

| Bits | Field |
|---|---|
| 1 | Kept, but nothing reads it (`0x461907`, kept at the decoder's +0x4a590): 0 in every block of both files |
| 3 | The block's type: 0 long, 1 long before short ones, 2 long after short ones, 3 eight short ones (`0x46193c`) |
| 7 | Type 3 only: for windows 1 to 7, a 0 where a new group of windows starts (`0x462130`) |
| 1 | Mid and side (`0x462280`): if 1, a bit for each band of each group, 1 where that band is coded as mid and side |

A decoder set up with option 1 reads no such bit: the blocks then start
with the type (`0x4618df`). The game sets no options (`0x428a18`)
*(from the code)*.

Types 4 to 7 never come in the game's sounds (counted over both files'
blocks). 4, 5 and 6 have bands of their own (88, 79 and 79, from tables
at `0x4afbf8` and on) and another transform (`0x4641d0`); 7 is a long
block with type 2's ending *(from the code)*. Reluva refuses them.

A long block has one window of 1,024 coefficients and 49 bands; type 3
has eight windows of 128, 14 bands each, 112 in all, numbered window by
window. The windows of a group share their scale factors.

Then each channel in turn (`0x462510`): its sections, its scale factors
and its coefficients.

### Sections

Runs of bands coded with one book (`0x462580`), until the runs cover
every band: 4 bits of book, then the run, 5 bits in a long block and 3
in a short one. A run of all ones (31 or 7) adds to the next run's
bits; the runs must end exactly on the last band. Book 0 is silence.

### Scale factors

For each group, in order, and each band (`0x462880`): if any window of
the group codes the band, a scale factor. The first of the block is 7
bits; each after is the last plus a Huffman code from the scale factors'
tree, less 60 (`0x462d6a`). Each must be 0 to 96, or the block is
refused. A scale factor *s* multiplies a band by:

- 10<sup>*s*/10</sup> × 16, rounded, over 32, for *s* below 20;
- 10<sup>*s*/10</sup> / 2, rounded, from 20 to 96 (`0x463950`).

### Coefficients

For each section, each band, a code at a time from the section's book's
tree (`0x462e10`):

- **Books 1 to 8** code four values, 4-bit, signed, from the code's
  bits 15 to 12, 11 to 8, 7 to 4 and 3 to 0.
- **Books 9 to 15** code two, 7-bit, signed, from bits 14 to 8 and 6
  to 0.
- **Book 15's** 16 and -16 are escapes: a run of 1 bits ended by a 0,
  then 4 more bits than the run's ones; the value is those bits plus 2
  to the power of their number, with the escape's sign.

Each value *q* becomes |*q*|<sup>1.5</sup>, with its sign (from a table
of 10,000, `0x461d40`), times the band's scale factor's gain.

### Mid and side

With mid and side, for each band marked, in each window of its group,
with the two channels' coefficients *a* (channel 0) and *b* (channel 1):
channel 1 becomes *a* + *b*, and channel 0 *b* − *a* (`0x464c10`).

### The transform

Each window's coefficients go through a DCT-IV of its size, 1,024 or
128 (`0x464e40`: twiddles, a complex FFT of half the size at `0x45fb10`,
twiddles), then are joined to the last block's (`0x463ae0`). With *x*
the DCT-IV's output, *p* the half kept from the window before, and the
window's pairs (*w*<sub>0</sub>, *w*<sub>1</sub>) for each *i* below
*n*, half the window (`0x464d10`):

- out[*i*] = *p*[*n* − 1 − *i*] × *w*<sub>1</sub> − *x*[*n* + *i*] × *w*<sub>0</sub>
- out[2*n* − 1 − *i*] = *x*[*n* + *i*] × *w*<sub>1</sub> + *p*[*n* − 1 − *i*] × *w*<sub>0</sub>

Each type joins its own way:

- **Type 0:** the long join of the whole block, and its first 512
  outputs kept for the next.
- **Type 1:** the same, but what's kept is *x*'s outputs 511 down to
  64 times the long scale, then outputs 0 to 63 times an eighth
  (`0x464e20`, `0x464df0`): a short block's start.
- **Type 2:** the first 448 samples are those kept; samples 448 to 575
  join the last block's kept half to *x*'s outputs 960 to 1,023 with
  the short window (`0x464d80`); 576 to 1,023 are *x*'s outputs 959 down
  to 512 times the long scale. The first 512 are kept.
- **Type 3:** the first 448 samples are those kept, each short window
  joined to the one before on 64 pairs: windows 0 to 3 give samples 448
  to 959, window 4 the last 64 and the start of what's kept, windows 5
  to 7 the rest of it, and window 7's first half ends it.

The long window's pairs are (*w*[*i*], *w*[1,023 − *i*]) times
−√2/1,024, from a table of 1,024 at `0x4adb28`, and the short's
(*w*[*i*], *w*[127 − *i*]) times −√2/128, from one of 128 at
`0x4acf28` (`0x464fc0`). Both windows rise from 0 to 1 and each value's
square and its mirror's add to 1. For rates above 24,000 a second
another long window is used, at `0x4aaf28` *(from the code)*; the
game's sounds are all below.

Last, each sample is held to −32,768 to 32,767 and rounded to the
nearest (`0x460940`); the channels are interleaved, channel 0 first.

### Tables in Scooby.exe

| Address | What |
|---|---|
| `0x47a5b8`, `0x47a6fc`, `0x47a840`, `0x47b204`, `0x47bbc8`, `0x47e14c`, `0x4806d0`, `0x486d54`, `0x48d3d8`, `0x48d79c`, `0x48db60`, `0x48e264`, `0x48f028`, `0x4903ac`, `0x491a70` | Books 1 to 15's trees (from the setup at `0x4604a0`) |
| `0x493c74` | The scale factors' tree |
| `0x4aae28` | The long block's 49 bands' ends, 16-bit |
| `0x4aaed4` | The short window's 14 bands' ends, 16-bit |
| `0x4adb28` | The long window, 1,024 floats |
| `0x4acf28` | The short window, 128 floats |

A tree is a run of 32-bit nodes from its first: a node with 0x10000 set
is a branch, a 0 bit going on by its low 16 bits and a 1 bit to the
next node; any other is a leaf, its value the code's (`0x462d2e`).

## In Reluva

`src/engines/scoobydoo/formats/epac.cpp` (`EpacDecoder`) decodes a
sound's blocks in turn, with the tables read from the player's own
`Scooby.exe` (`readEpacTables`, which checks each one's shape: the
windows' squares, the bands' ends rising to 1,024 and 128).
`SoundFile::decode` in `src/engines/scoobydoo/formats/sounds.cpp` uses it,
so `reluva-tool scoobydoo mma-sound <game folder> <file> <entry> <file.wav>`
writes any sound, and `reluva-tool scoobydoo mma-check <game folder> <file>...`
decodes them all. The DCT-IV is done as a complex FFT of half its size,
in doubles: the game's own steps, in floats, round otherwise, so samples
can differ by 1.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s decoder, read from its
  instructions with `reluva-tool pe-disasm` and with the angr
  decompiler run on our own copy, and written out in our own words
  above.
- **How it was checked:** the game's own decoder was run on its own,
  from the setup to the output, under the Unicorn CPU emulator, by a
  scratch script of ours
  ([Working files not included](../REVERSE_ENGINEERING.md#working-files-not-included)); it
  gave what the game gave in a run of the interpreter, the title
  music's 214 blocks within 1. Each stage of a prototype of ours was
  checked against its state: the coefficients after the parsing, then
  the samples. Then Reluva's decoder against it, on thirteen sounds (two
  pieces of music, and lines in both files, mono and of every block type),
  within 1 on every sample; and every EPAC sound in both files decoded
  by `mma-check`. A scratch program of ours counted the first bit and
  the type of every block in both files, and the game was run with
  `play -watch` on its decoders' setup. `scoobydoo.unit.epac` checks the decoder on blocks
  built in the test, with made-up tables, against the transform written
  out the long way.

## Open questions

- What the header's first bit was meant for: the decoder keeps it and
  never reads it, and it is 0 in all 136,725 blocks.

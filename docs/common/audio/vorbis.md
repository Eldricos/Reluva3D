# Ogg Vorbis

## What it is

Xiph's compressed sound (`.ogg`), as games have had it since 2000, and as
CD tracks are often kept. Two decoders read it, both behind
`reluva::audio::decodeVorbis` (`src/audio/compressed.cpp`):

- [stb_vorbis](../../../third_party/stb/README.md), for nearly all files;
- one of Reluva's own, `src/audio/vorbis_floor0.cpp`
  (`decodeVorbisFloor0`), for a stream stb_vorbis can't open. It reads
  those with floors of type 0, which Xiph's encoder made until 2001.

## What Reluva supports

Any number of channels, to 16-bit samples, the channels in turn. Files
joined end to end play on, if they have the same channels and rate. The
last page's position cuts off what's past the end of the sound. A damaged
file is decoded as far as it can be read; no page's checksum is looked at.

Reluva's own decoder reads all of Vorbis I but floors of type 1. A stream
with floors of both types isn't read; none has been seen. stb_vorbis
doesn't open a stream with blocks of 64 or 128 samples, so one of those
with floors of type 1 isn't read either.

## The format

Xiph's specification has all of it. In short, for Reluva's own decoder:

- **Packets.** An Ogg page lists its packets' sizes in bytes of up to 255,
  a smaller one ending a packet. The first packet says what the stream is,
  the second has comments, the third the set-up: codebooks, floors,
  residues, and how channels use them. Each other one is a block.
- **A block** is of one of two sizes, and overlaps the ones beside it. For
  each channel it has a floor, the outline of the spectrum, and a residue,
  the detail; the two multiplied are the spectrum's lines. Where one of
  two coupled channels has a floor, both have a residue.
- **A floor of type 0** is an amplitude and a filter's line spectral pairs,
  angles from codebooks. Its height at a line depends on the line's place
  on the Bark scale, in as many steps as the set-up says.
- **A channel is silent in a block** where its amplitude is 0, the packet
  ends within its floor, or the floor names a codebook that isn't there.

The inverse transform is a DCT of type 4, by way of a complex Fourier
transform of a quarter of the block, and its ends folded out.

**The floor's formula magnifies rounding.** The filter's response is
divided by, then raised to a power, so where a filter is sharp the last bit
of a 32-bit float becomes a step or more of 16-bit sound. Reluva works it
out in 64 bits; other decoders, in 32, differ from it by that much.

## Sources and checks

- **Where the facts come from:** Xiph's
  [Vorbis I specification](https://xiph.org/vorbis/doc/Vorbis_I_spec.html)
  and [Ogg's framing](https://xiph.org/ogg/doc/framing.html). The first
  only calls a floor with an impossible codebook undecodable: that its
  channel is silent, and the block's others aren't, is what Xiph's decoder
  does, run on such a file.
- **How it was checked:** Ghost Hunters Majesty Manor's 43 sounds (1,047
  seconds, by the encoder of 31 October 2000) against Xiph's own decoder,
  libvorbis 1.3.7. All are as long, and no sample differs by more than 1
  of 16-bit sound, but for three pieces of music, where at most one in 900
  differs by 2 or 3. FFmpeg 6.1.1 gives the same, but leaves out 128 samples of 8 short
  ones. `common.unit.vorbis` makes files in code, of every type of residue,
  with and without coupling, and compares them with the specification's
  formulas worked out directly; it also plays them cut short, joined and
  damaged. libvorbis gives the same of those files.
- **Confidence:** published.

## Used by

- Every engine that plays `.ogg` files, through `decodeSound`
  (`src/audio/decode.h`).
- Floors of type 0: **`tgb`**, for The Haunting of Majesty Manor's sounds
  ([sound.md](../../engines/tgb/games/majestymanor/systems/sound.md)).

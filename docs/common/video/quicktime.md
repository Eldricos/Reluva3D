# QuickTime movies

## What it is

`src/video/quicktime.{h,cpp}` (`reluva::quicktime::Movie`) reads QuickTime
movie files (`.mov`, and QuickTime VR's `.scene`): their tracks, samples
and edits. `quicktime_pictures.cpp` beside it puts QuickTime's picture
codecs behind one interface (`PictureDecoder`), which a movie's video
tracks and [PICT pictures](pict.md) both use.

## What Reluva supports

- **Containers:** the header (`moov`) before or after the media, plain or
  zlib-compressed (`cmov`); any number of tracks of any type, disabled ones
  included; edit lists; chunk offsets of 32 bits; key samples; track
  references.
- **Pictures:** [Cinepak](cinepak.md), [Sorenson Video 1](svq1.md),
  [Apple Graphics](smc.md), [Apple Video](rpza.md),
  [Animation](qtrle.md), JPEG frames and raw 24-bit ones.
- **Sound:** PCM (`twos`, `sowt`, `raw `) of 8 or 16 bits, and
  [IMA 4:1](../audio/ima4.md), mono or stereo.
- **Not handled:** media in other files, 64-bit offsets, fragmented (MP4)
  movies, Animation and raw pictures of other depths, and a sound track
  with more than one description (the first is used for all of it).

## The format

Every number is big-endian.

- A file is atoms: a 32-bit size with these 8 bytes in it, a
  four-character type, and the contents. A size of 0 is the rest of the
  file; 1 means that a 64-bit size follows the type.
- `moov` holds `mvhd` (units a second, and the length in them) and a
  `trak` a track. A compressed header is a `moov` with a `cmov` in it:
  `dcom` names the method (`zlib`), and `cmvd` holds the unpacked size and
  the packed `moov`.
- In a `trak`: `tkhd` (flags, 1 for enabled; id; layer; matrix; size),
  `edts`/`elst` (edits), `tref` (lists of other tracks' ids, by kind), and
  `mdia`: `mdhd` (the track's own units a second), `hdlr` (its type:
  `vide`, `soun`, `qtvr`...) and `minf`/`stbl`, the sample tables.
- **Sample tables:** `stsd` describes the samples; `stts` gives their
  times, as runs of (count, length); `stsz` their sizes; `stco` where each
  chunk is in the file; `stsc` how many samples a chunk has, from a chunk
  on; `stss` which samples are key ones (all, where there's none).
- **Sound's sample tables** count single frames of 1 byte, whatever their
  real size. An `ima4` chunk of n frames is n / 64 packets a channel.
- **An edit** is a length in the movie's units, a start in the track's (-1
  for nothing shown or heard), and a rate of 16.16 bits. The edits follow
  one another; between them they are the track as the movie plays it.
- **A palette** follows a video description's 86 bytes when its colour
  table id is 0: a seed, flags, the last entry's number, and entries of
  four 16-bit numbers (index, red, green, blue).

## Sources and checks

- **Where the facts come from:** Apple's published *QuickTime File Format*.
  Sound's sizes of 1 were seen in the files.
- **How it was checked:** `common.unit.quicktime` builds movies in code, with plain
  and compressed headers, an empty edit, a half-speed one, references,
  key samples, pictures and sound, and a file cut short. On The Crystal
  Key's two CDs, every enabled or disabled track's frames matched FFmpeg's
  decoding: Cinepak 640 tracks (49,940 frames), Sorenson Video 1 126
  (22,701), Apple Graphics 72 (273), Animation 3, Apple Video 1 (27); and
  every sample of 254 IMA 4:1 and 34 PCM sounds. (Edits were left out of
  that comparison, on both sides.)
- JPEG frames weren't compared with FFmpeg's: decoders may round apart.
- **Confidence:** published unless marked.

## Used by

- **`ishell`**: The Crystal Key's movies, panoramas and music
  ([its README](../../engines/ishell/games/crystalkey/README.md)).

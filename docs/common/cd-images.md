# Mixed-mode CD images

## What it is

`src/common/cue.cpp` reads CUE track boundaries and extracts Red Book
audio. `src/common/iso9660.cpp` reads the data track for imports.

## What Reluva supports

CUE sheets with BINARY or MOTOROLA track files can be used to extract
numbered 44.1 kHz, 16-bit stereo WAVs. The data reader accepts the
primary ISO 9660 tree in MODE1/2048 and MODE1/2352 tracks with contiguous
file extents. Names come from the primary volume descriptor, or from
Joliet's when an import asks for long ones (`IsoImage::Names::kLong`).
Rock Ridge and multi-extent files are outside this subset.

A zip archive on an image, or an installer that's one, is read where it is
(`ZipArchive::open` with an `IsoImage`), and an import takes files out of
it (`ImportPlan::File::zip`).

## The format

CUE indices express track positions in sectors at 75 sectors per second.
The shared CUE parser resolves each track to a byte offset and length.
For raw Mode 1 data sectors, the 2,048 user bytes start 16 bytes into
each 2,352-byte sector. A MODE1/2048 image stores just those user bytes.

The ISO volume descriptor set begins at sector 16. A primary volume
descriptor has identifier `CD001`, reports the logical block size and
contains the root directory record. A directory record holds its extent,
length, flags and identifier. The reader checks the two byte orders for
the extent and length and removes the identifier's ISO version suffix
for the imported filename.

**Joliet** is a second tree over the same files. Its volume descriptor
is a supplementary one (type 2) with an escape sequence of `%/@`, `%/C` or
`%/E` at byte 88, and is laid out as the primary one. Its names are
big-endian UCS-2, up to 64 characters.

## Sources and checks

- **Confidence:** published for the format and checked with the mixed-mode test.
- The Mode 1 sector layout is specified by ECMA-130. The primary
  volume descriptor and directory records are specified by ECMA-119,
  Joliet by Microsoft's published *Joliet Specification*.
- `common.unit.files` reads a disc with both trees made in code. By
  its long names, both of The Crystal Key's CDs list as Windows shows them.
- The mixed-mode import test constructs a raw Mode 1 track with a file
  crossing a sector boundary and one audio sector. It checks extracted
  bytes, WAV output and cancellation cleanup.
- `common.unit.files` opens a zip archive on a raw Mode 1 track, over
  several sectors, and imports a file from it. Mini Golf Master 2's
  installer was read so from its CD's image.
- Ultimate Yahtzee's primary volume descriptor puts XA metadata in the
  root record after its extent fields. The reader uses those extent
  fields and checks interleave and extent flags on entries in the
  directory blocks. Import from the original disc image produced six
  WAV payloads that matched the source audio sectors byte for byte.

## Used by

- Ultimate Yahtzee [imports CD images and plays their tracks](../engines/yahtzee/systems/audio.md).
- Mini Golf Master 2 [imports its CD's installer](../engines/lithtech/games/mgm2/formats/files.md#importing-it) from an image.
- The Crystal Key [imports its CDs](../engines/ishell/games/crystalkey/README.md#using-it) by their long names.

# Mixed-mode CD images

## What it is

`src/common/cue.cpp` reads CUE track boundaries and extracts Red Book
audio. `src/common/iso9660.cpp` reads the data track for imports.

## What Reluva supports

CUE sheets with BINARY or MOTOROLA track files can be used to extract
numbered 44.1 kHz, 16-bit stereo WAVs. The data reader accepts the
primary ISO 9660 tree in MODE1/2048 and MODE1/2352 tracks with contiguous
file extents. Directory names come from the primary volume descriptor.
Joliet, Rock Ridge and multi-extent files are outside this subset.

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

## Sources and checks

- **Confidence:** published for the format and checked with the mixed-mode test.
- The Mode 1 sector layout is specified by ECMA-130. The primary
  volume descriptor and directory records are specified by ECMA-119.
- The mixed-mode import test constructs a raw Mode 1 track with a file
  crossing a sector boundary and one audio sector. It checks extracted
  bytes, WAV output and cancellation cleanup.
- Ultimate Yahtzee's primary volume descriptor puts XA metadata in the
  root record after its extent fields. The reader uses those extent
  fields and checks interleave and extent flags on entries in the
  directory blocks. Import from the original disc image produced six
  WAV payloads that matched the source audio sectors byte for byte.

## Used by

- Ultimate Yahtzee [imports CD images and plays their tracks](../engines/yahtzee/systems/audio.md).

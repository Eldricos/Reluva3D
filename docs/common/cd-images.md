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
They're given in UTF-8, the primary volume's read by the
[code page](code-pages.md) the import says, Western if it says none.
Rock Ridge and multi-extent files are outside this subset.

`src/common/game_disc.cpp` is for imports that take a CD either way: a
`GameDisc` is a folder (the CD, a copy of it, a mounted image) or an image,
its files found and read alike. `gameDiscsIn` gives all those a folder may
hold, so CDs copied or imaged side by side are found together.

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

The primary volume's names should be ASCII. Discs made in Japan can have
Shift-JIS there all the same, some of its characters ending in the byte
of a backslash.

**Joliet** is a second tree over the same files. Its volume descriptor
is a supplementary one (type 2) with an escape sequence of `%/@`, `%/C` or
`%/E` at byte 88, and is laid out as the primary one. Its names are
big-endian UCS-2, up to 64 characters.

## Sources and checks

- **Confidence:** published for the format and checked with the mixed-mode test.
- The Mode 1 sector layout is specified by ECMA-130. The primary
  volume descriptor and directory records are specified by ECMA-119,
  Joliet by Microsoft's published *Joliet Specification*.
- `common.unit.files` reads a disc with both trees made in code, and one
  with Japanese names. Galaxy Angel's first CD has such a name, and no
  Joliet tree. By its long names, both of The Crystal Key's CDs list as
  Windows shows them.
- `common.unit.game_disc` reads the same file from a folder, an ISO image
  and a raw track, and finds CDs side by side.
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
- The Crystal Key [imports its CDs](../engines/ishell/games/crystalkey/README.md#using-it) by their long names.
- Galaxy Angel [imports its four CDs](../engines/ikusa/games/galaxyangel/formats/files.md#in-reluva), or their images.
- Battlegammon [imports its CD](../engines/director/games/battlegammon/README.md#using-it) by its long names.

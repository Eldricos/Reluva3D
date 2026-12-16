# Scooby-Doo! Jinx at the Sphinx: MMFW resource files (`.MMP`, `.MMA`, `.MMF`, `.MMS`)

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/mmfw.cpp`, `src/engines/scoobydoo/formats/pictures.cpp`, `src/engines/scoobydoo/formats/scripts.cpp` · **Checked on:** the GSP CD's eight resource files, each read to its end and its checksum matched, every picture drawn (December 2026) · **Confidence:** from the code unless marked

## Overview

The game keeps its pictures, sounds, films and scripts in MMFW resource
files, four kinds with one layout: a header, a table of where each entry
starts, a table of each kind's own, then the entries' data.

| Kind | Tag | Files | Entries |
|---|---|---|---|
| Pictures | `MMFW Pictures` | `HD.MMP`, `Mummy.MMP` | 1,613 and 2,091 |
| Sounds | `MMFW Sounds` | `HD.MMA`, `Mummy.MMA` | 507 and 1,305 |
| Films | `MMFW Films` | `Mummy_HD.MMF`, `Mummy.MMF`, `Mummy_02.MMF` | 4, 10 and 43 |
| Scripts | `MMFW Scripts` | `Mummy.mms` | 1,666 |

The `HD` files are on the hard disk, the rest on the CD
([systems/game-files.md](../systems/game-files.md)). The framework came
from the Macintosh: the files are big-endian but for the scripts, their
times count from 1904, and their points and rectangles put the vertical
before the horizontal, as QuickDraw's do.

## Layout

The numbers are in the byte order the header gives: big-endian (`MM`) in
pictures, sounds and films, little-endian (`II`) in scripts.

### The header

Read at `0x418120`, for every kind.

| Offset | Size | Field |
|---|---|---|
| `0x00` | 16 | The kind's tag, padded with zeros: the program compares it with the one it expects |
| `0x10` | 2 | The byte order: `MM` or `II` (read at `0x428e80`) |
| `0x12` | 2 | Version: 3, or the program refuses the file |
| `0x14` | 4 | Checksum of the file from `0x18` to its end ([The checksum](#the-checksum)) |
| `0x18` | 2 | 10000 in `HD.MMP` and `HD.MMA`, 3000 in `Mummy.MMF`, 2000 in `Mummy_02.MMF`, else 0 |
| `0x1a` | 4 | `0x2e0f2ac1` in `HD.MMP`: the same as at `0x1e` but in `HD.MMA`, where they're close |
| `0x1e` | 4 | |
| `0x22` | 2 | The number of entries, *n* |
| `0x24` | 4 × (*n* + 1) | Each entry's offset in the file. The last is the file's size, so an entry runs to the next one's offset |

The program has messages for a bad time stamp ("Bad time stamp for
picture resource file") beside a bad header, version and checksum. The
fields at `0x1a` and `0x1e` are probably the time stamps *(guessed)*.

### Names and times

Read at `0x418a60`, after the offsets, in pictures, sounds and films.

| Size | Field |
|---|---|
| 2 | 0, or the program refuses the file |
| 32 × *n* | Each entry's name, padded with zeros: `AhmedSzALips_01`, `GLBLcursorPawOpen_0004.PICT`, `BDtravelFirst.flm` |
| 4 × *n* | Each entry's time, in seconds since 1 January 1904: between March and September 2001 in the pictures and sounds, 0 in the films and in 32 pictures |

### The pictures' table

Read at `0x413e70`. Each field is held for all *n* entries at once, one
field after the other.

| Size | Field |
|---|---|
| 2 | 12, or the program refuses the file |
| *n* | A byte, its meaning not known: 41 in 1,500 of `HD.MMP`'s entries, 0 in 112 and 47 in 1; 1 in 920 of `Mummy.MMP`'s, 32 in 850, 9 in 193, 3 in 74, and 7, 0, 40, 15 or 44 in the other 54 |
| *n* | The picture's flags: 1, a palette; 16, runs ([The pictures' pixels](#the-pictures-pixels)). 4 and 8 are set in many; Reluva leaves them aside, and every picture still draws |
| 4 × *n* | The picture's size: its height, then its width, 2 bytes each (read at `0x42aec0`) |
| 4 × *n* | Its size unpacked, or 0 if it's stored unpacked: 1,501 of `HD.MMP`'s are packed, and 209 of `Mummy.MMP`'s |
| *n* | A byte: 1 in a picture with a palette, else 0 |
| 2 | How many palettes follow: 0 in both files |
| 1024 × that | Palettes, each read at `0x428710` *(inferred)* |

### The pictures' pixels

A packed picture is unpacked first, by the code at `0x42b560`: a stream
of literal bytes and copies of what has already come out, which ends
with a copy from no distance. What a code byte means depends on what came
before it:

| Code | When | What it does |
|---|---|---|
| 18 to 255 | The stream's first byte | Copies its value less 17 literal bytes |
| 0 to 15 | After a copy's trailing literals were none | Copies that many literals, plus 3; 0 is a longer run: 15, plus 255 for each 0 byte after it, plus the first byte that isn't |
| 0 to 15 | Just after a literal run | Copies 3 bytes from 2,049 back or more: by its bits 2 to 3 and the next byte's 8 |
| 0 to 15 | After a copy | Copies 2 bytes from up to 1,024 back: the same bits |
| 16 to 31 | Any time | Copies a length in its low 3 bits (0, longer, as above, from 7) plus 2, from 16,384 back or more by its bit 3 and the next two bytes' 14 bits; no distance at all ends the stream |
| 32 to 63 | Any time | Copies a length in its low 5 bits (0, longer, from 31) plus 2, from up to 16,384 back, by the next two bytes' 14 bits |
| 64 to 255 | Any time | Copies its bits 5 to 7 plus 1, from up to 2,048 back, by its bits 2 to 4 and the next byte's 8 |

After a copy, the low 2 bits of its last byte but one (the code
itself, or the first of its two distance bytes) are how many literal
bytes follow it, 0 to 3. The table's unpacked size is
the size this comes to, for every packed picture *(confirmed)*.

The pixels, packed or not, are then:

- **With a palette** (flag 1): 256 colours of 4 bytes first, and then
  each pixel is a byte, a colour's number. Without one, each pixel is its
  4 bytes.
- **A colour** is 4 bytes: how see-through it is, 0 opaque and 255 not
  there at all, then red, green and blue. The see-through ones soften
  the edges of the gang's outlines and shadows *(inferred)*.
- **With runs** (flag 16): 2*h*+1 two-byte offsets, from where they
  start: each row's runs, then each row's pixels, the runs' end being the
  pixels' start. A row's runs are bytes, pixels skipped and drawn by
  turns, starting with a skip and coming to the picture's width; the
  pixels drawn are taken in order. Pixels of 4 bytes start on a multiple
  of 4, so the last row's runs may end in a byte or more of padding,
  which is past the row's width.
- **Without runs**, each row is its pixels, padded to a multiple of 4
  bytes.

The gang, the things over a background and the toolbar mostly have
runs. Of the 47 backgrounds (`BKGD_`), 37 are whole rows of 4-byte
pixels stored unpacked, and 10 have a palette. All 3,704 pictures in the two files read this way, each row
coming to the picture's width and each row's pixels to its end
*(confirmed)*.

### The sounds' table

Version 8, then a field at a time for every sound, as in the pictures'
table. These four fields were read off the two files by a script of our
own, and their meanings from how the program uses them; more follow, not
read yet:

| Size | Field |
|---|---|
| 2 | 8 |
| *n* | A byte of flags: 8 for two channels, 64 for lips; 1 and 4 in every sound |
| *n* | A byte: its low two bits the codec (read at `0x41de30`), 1 SoundBytes, 2 EPAC; the rest (`0x41de50`) 2 in SoundBytes, 8 or 15 in EPAC |
| 4 × *n* | With lips, how many lip shapes; else 0 |
| 4 × *n* | Its size once unpacked, 16-bit samples |

Speech is EPAC with lips (flags 69), music EPAC with two channels
(flags 13); the SoundBytes sounds are the sign-in's prompts, effects
and a few lines. Of the 1,812 sounds in the two files, 1,676 are EPAC
and 136 SoundBytes.

A lip shape is a 25th of a second *(inferred)*. The game's sound
buffers are 22,050 samples a second, 16-bit, one channel (as it sets
them up with DirectSound in a run), so a 25th of a second is 1,764
bytes, and every sound with lips longer than six seconds has an
unpacked size between 1,753 and 1,777 times its number of shapes. The
rate is the same for SoundBytes: `Note1.AIF` decoded at it is a note of
552 Hz, a C♯ *(inferred)*.

### The sounds' entries

An entry is, in turn:

- **Its lips**, if flag 64 is set: a byte for each 25th of a second,
  0 to 40, how open the mouth is *(inferred: they are 0 in the
  silences at a line's start and end)*.
- **For EPAC, its blocks' sizes:** a two-byte size for each block of
  1,024 samples a channel (2,048 unpacked bytes, 4,096 with two
  channels), then the blocks. For every EPAC sound in both files the
  lips, the sizes and the blocks come to the entry's size *(confirmed)*.
  The program passes each block to the decoder on its own (`0x428b60`,
  calling `0x45f470`), with the rate and channels from the flags.
- **For SoundBytes, a byte a sample**, interleaved by channel: half the
  unpacked size in every one *(confirmed)*. Read at `0x42c570`: a byte
  is looked up in a table of 256 16-bit values in `Scooby.exe` at
  `0x4a5eb8`. Codes 0 to 47 are levels, rising from 1 to 30,826, and
  128 to 175 the same below 0. The rest are steps added to the
  channel's last sample: 48 to 55 are 8 to 15 times 256, each 8 codes
  after a half of the last, down to 112 to 119 for 8 to 15, then 120 to
  127 for 0 to 7, and 176 on the same steps down. 248 is 0 itself, not
  a step.

EPAC is a perceptual coder, a library built into the program
(`UUEPAC::DecompressFromBufferedInput`, by its run-time type name), of
some 4,500 instructions from `0x45f270` to `0x464fb4`, with state of
over 300 KB (`0x45f28c`). It takes rates of 8,000 to 44,100 a second.
It isn't decoded yet.

### The films' table

Read at `0x408c50`. As with pictures, a field at a time.

| Size | Field |
|---|---|
| 2 | 9, or the program refuses the file |
| *n* | A byte: 0 or 4 |
| *n* | A byte: 0 in every film |
| 8 × *n* | The film's frame: top, left, bottom, right (read at `0x42afe0`): 0, 0, 480, 640 in every film |
| 4 × *n* | A different value in each film, in the hundreds of thousands to a million |

The program reads more fields after these, some only when a flag is set.
Their sizes on the CD don't yet fit a single reading.

### The scripts' table

Read at `0x41a180`, after the offsets: no names or times. The fields
past the classes' sizes were read off `Mummy.mms` itself, not the
program's reader, so they are *inferred* from how they fit. Each part
follows the last with no gap; in `Mummy.mms` they start at `0x1a28`,
6930, 9056, 15720 and 19052, and the first entry at 71663.

| Size | Field |
|---|---|
| 2 | 12, or the program refuses the file |
| 2, 2 | `0xffff`, `0xffff` in `Mummy.mms` |
| 4, 4 | 1, 1665: *n* − 1, the last entry's number *(guessed)* |
| 2 | 0 |
| 2 | The number of classes, 104 |
| 2 × that | Each class's record size in bytes, from 4 to 204, as every entry but 135 is a whole number of them *(inferred)* |
| | The classes' names: [a name table](#the-scripts-name-tables) |
| 4 × *n* | Each entry's number of records |
| 2 × *n* | Each entry's class, a number into the two lists above |
| | The entries' names: a name table |

The names of the classes are those of the game's objects:
`LogicStatement`, `Sequence`, `ExitMolecule`, `CommonInteractionScene`,
`BoatPuzzleCounterweight` and 94 more are used. The entries are named
too: entry 0 is `theMummyApplication`, the rest are scenes, their
parts, the game's items and the pictures and sounds they use, such as
`theBoatPuzzleGameScene` and `bpFishCountSpooky02`. What they hold, as
far as it's been read, is in [the scripts](../systems/scripts.md).

#### The scripts' name tables

| Size | Field |
|---|---|
| 2 | The number of names |
| 4 | The size of the names' pool, in bytes |
| 4 × that number | Each name's offset in the pool |
| The pool's size | The names, each ending in a zero byte |

#### The scripts' entries

An entry is its number of records, each of its class's size, one after
the other, which adds up for 1,531 entries *(inferred)*. The other 135
hold more after their records: the 134 `Animation` entries their own
name, each ending in a zero byte, and the one `SceneSplashScreen`,
`theMoviesScene`, the names of the three films it plays
(`TLCLOGO.AVI`, `WBLOGO.AVI`, `IBSLOGO.AVI`), which its records name
by where each starts: 0, 12 and 23. What an animation's records hold is
in [the scripts](../systems/scripts.md#animations).

In a record, numbers are 16 or 32 bits, little-endian, and the
records' classes give no names to their fields. What was found by
reading them:

- **A reference to another entry** is a 32-bit number, minus the
  entry's number: `0xfffffbb0` is entry 1104. −1 is entry 1,
  `Daphne_A`: `daphneAAvatar` names her animation so, and the game draws
  her at the dig site with it *(confirmed)*. As −1 also fills many fields
  that aren't references, a field not known to be one isn't taken to
  name entry 1. A few are 16 bits,
  minus the number in 16 bits: the boat puzzle's piles of fish and
  barrels name the gang's animations so, `0xfffb` for `Scooby_A`
  *(inferred)*.
- **A picture or a sound** is a 16-bit number and a 16-bit file: 0 or
  10000. 10000 is the number at `0x18` in `HD.MMP` and `HD.MMA`, so 0
  is probably `Mummy.MMP` or `Mummy.MMA` *(guessed)*.
- **Weights** are 32-bit floats: the boat puzzle's fish weigh
  `0x3e800000`, `0x3f000000`, `0x3f800000` and `0x40000000`, a quarter,
  half, one and two pounds, as their names say.
- **Points and rectangles** put the horizontal first, unlike the other
  files: an exit's rectangle is left, top, right, bottom, in the
  screen's 640 by 480.

### The checksum

Built at `0x428580` and run at `0x4285c0`. It works as a CRC-32 does,
high bit first, from 0, with no final inversion, a byte at a time:
`crc = crc << 8 ^ table[(crc >> 24) ^ byte]`. But its table is its own:
entry *i* is 0x04C11DB7 shifted left by each bit set in *i*, XORed
together. A true CRC's table differs from it in entries with bit 6 or 7
set, so the result isn't CRC-32/MPEG-2's: for the bytes `123456789` it
is `96fc4b4b`, where CRC-32/MPEG-2 gives `0376e6e7`. The program checks
it only when asked to (a flag at `0x42f` in the file's object).

## In Reluva

- `src/engines/scoobydoo/formats/mmfw.cpp` (`ResourceFile`) reads the
  header, the offsets, and the names and times, checks the offsets
  against the file's size, and reads an entry, the kind's own table or
  the checksum when asked.
- `reluva-tool scoobydoo mmfw-list <file>` lists the header and the
  entries, `reluva-tool scoobydoo mmfw-extract <file> <folder>` writes
  the entries out as files, and `reluva-tool scoobydoo mmfw-check
  <file>...` checks the checksums.
- `src/engines/scoobydoo/formats/scripts.cpp` (`ScriptFile`) reads the
  scripts' table: the classes, and each entry's name, class and number
  of records, and reads an animation into frames. `reluva-tool scoobydoo
  mms-classes <file>` lists the classes, `reluva-tool scoobydoo mms-dump
  <file> [entry...]` the entries and their records, and `reluva-tool
  scoobydoo mms-animation <file> <entry>...` animations as frames.
- `src/engines/scoobydoo/formats/pictures.cpp` (`PictureFile`) reads the
  pictures' table, unpacks a picture and draws it as RGBA.
  `reluva-tool scoobydoo mmp-picture <file> <entry> <file.png>` writes
  one out, and `reluva-tool scoobydoo mmp-check <file>...` draws every
  picture and says which, if any, it couldn't.
- `src/engines/scoobydoo/formats/sounds.cpp` (`SoundFile`) reads the
  sounds' table's first fields and splits an entry into its lips,
  blocks and samples, and decodes the SoundBytes sounds with the table
  read from the player's own `Scooby.exe`.
  `reluva-tool scoobydoo mma-sound <game folder> <file> <entry> <file.wav>`
  writes a sound out and lists its lips, and
  `reluva-tool scoobydoo mma-check <game folder> <file>...` reads every
  sound and decodes the SoundBytes ones. EPAC, and the films' table and
  data, aren't decoded yet.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s readers, at the
  addresses given, read with `reluva-tool pe-disasm`; the eight files
  compared with each other.
- **The pictures' unpacking** was found by running the program in the
  interpreter: the reads of a picture's bytes from `HD.MMP`, and the
  code run just after, led to `0x42b560`. What it does was read from
  its instructions, and written out in our own words above.
- **The scripts' tables and records** past the classes' sizes: read off
  `Mummy.mms` with a script of our own, and the meanings checked by
  playing ([the scripts](../systems/scripts.md)).
- **How it was checked:** every file on the GSP CD opened, and each
  one's checksum matched; every picture drawn by `mmp-check`, and some
  compared by eye with the game's own frames; `scoobydoo.unit.mmfw` and
  `scoobydoo.unit.pictures` on bytes built in the tests.
- **The sounds:** the game's sound buffers' format printed in a run of
  the interpreter; the program's code that reads the table and the
  entries, and decodes SoundBytes, read from its instructions and
  written out in our own words above; every entry's parts against its
  size, by `mma-check`; an EPAC block's input and output recorded from
  the decoder in a run, which found the blocks' sizes in the entry.

## Open questions

- What the header's fields at `0x18`, `0x1a` and `0x1e` mean.
- The pictures' first byte, and their flags 4 and 8; the palettes after
  the table, of which there are none.
- How EPAC decodes a block.
- Where the program takes a sound's rate from: 22,050 for all is
  inferred.
- The rest of the films' table, and of the sounds' table: its two bytes,
  and the fields after the sizes.
- What the scripts' table's fields at `0x1a2a` to `0x1a32` hold.

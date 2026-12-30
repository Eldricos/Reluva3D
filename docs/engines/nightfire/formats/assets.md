# James Bond 007: Nightfire: the game's archive (`assets.007`)

> **Status:** decoded · **Code:** `src/engines/nightfire/formats/assets.cpp` · **Checked on:** the retail 1.0 archive, every file in it · **Confidence:** layout confirmed; behaviour from the code unless marked

## Overview

`bond/assets.007` holds all the game's data but its movies, music and
program files: its maps, models, textures, sounds, menu scripts, fonts
and configs. A retail 1.0 install has one, of 484,612,793 bytes: 126
folders (the root among them), at most 4 deep below the root, and 8,395
files, which unpack to 916,139,456 bytes. `Streams.dll` reads it, for
`engine.dll`, which opens it at start-up (`engine.dll` 0x430412c7) and
goes on without it if it isn't there. Addresses are `Streams.dll`'s, at
its preferred base 0x10000000, unless another module is named.

## Layout

Little-endian u32s throughout, with no padding: a header, the
directory, every file's bytes, and a trailer.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 1 |
| 4 | 4 | 3 |
| 8 | varies | The directory: the root folder, its subfolders within it (258,900 bytes in the retail archive) |
| after the directory | the stored sizes' sum | Each file's stored bytes, back to back, in the directory's order |
| file size − 20 | 4 | The digest's length: 16 |
| file size − 16 | 16 | The MD5 of the directory, from byte 8 to its end |

### The header

The reader's start (0x10006ce0) requires 1 and then 3 (0x10006f10,
0x10006f1b), and fails otherwise. What they stand for isn't known: a
version, perhaps *(guessed)*.

### A folder

Read by 0x10008aa0. The root folder is first, and each folder holds its
subfolders after its own files, so the directory is the tree depth
first.

| Field | Type | Notes |
|---|---|---|
| name length | u32 | |
| name | chars | No 0 after it. The root's is `ROOT` in the retail archive, and isn't part of the files' paths |
| subfolders | u32 | How many follow its files |
| name pool | u32 | The sum of each of its files' name lengths plus one: the room its files' names take with a 0 after each |
| files | records | Each a file record, until a name length of 0 |
| subfolders | folders | Each laid out the same way |

### A file record

| Field | Type | Notes |
|---|---|---|
| name length | u32 | 0 ends the folder's files, and nothing follows it |
| name | chars | No 0 after it |
| compressed | u8 | 1: one zlib stream; 0: stored as it is |
| size | u32 | Unpacked |
| stored size | u32 | In the archive; the same as the size when it's stored |

A record has no offset: the reader keeps a running count from 0
(0x1000905f), adds each stored size to it, and at the end adds where the
directory ends (0x1000a140). So each file's bytes follow the one before
it in the directory's order, and the stored sizes add up exactly to the
bytes between the directory and the trailer.

### Compressed files

A compressed file is one zlib stream (RFC 1950), with its two-byte
header and an Adler-32 at its end: `Streams.dll` imports zlib's
`inflateInit_`. Every compressed file in the retail archive starts
`78 9c`, unpacks to its size exactly, and ends with its Adler-32, with
nothing after it.

### Names

ASCII. In the retail archive, at most 42 characters, and 58 for a path;
the reader's limit is 255. Of its 8,395 paths, 2,285 have capital
letters, `.PNG` being the only capital extension, and no two differ only
in case. In every folder, the files' names and the folders' names are
each in order ignoring case, though 38 of those lists aren't in byte
order. A few textures' and one sprite's names have spaces, and copies'
leftovers ("Copy of", a space before the dot).

### What it holds

The top folders are `gui`, `maps`, `materials`, `models`, `movies`
(empty), `sound`, `sprites` and `textures`, with 29 files at the root.
By extension:

| Extension | Files | Bytes | Stored | Compressed |
|---|---:|---:|---:|---:|
| bsp | 53 | 425,230,964 | 78,628,010 | 53 |
| png | 5,290 | 310,369,627 | 310,369,627 | 0 |
| wav | 1,677 | 94,148,684 | 57,813,807 | 1,659 |
| mdl | 678 | 73,492,832 | 32,028,345 | 678 |
| lwv | 205 | 7,420,074 | 4,090,765 | 205 |
| nod | 34 | 2,847,882 | 911,945 | 34 |
| txt | 37 | 1,767,224 | 193,361 | 26 |
| rma | 133 | 405,084 | 131,620 | 133 |
| tit | 35 | 148,765 | 49,111 | 35 |
| wpt | 18 | 108,784 | 65,095 | 18 |
| dat | 15 | 65,465 | 20,178 | 15 |
| cfg | 13 | 49,890 | 16,056 | 13 |
| tex | 10 | 30,922 | 3,108 | 10 |
| rvs | 35 | 21,636 | 14,343 | 8 |
| lst | 2 | 15,183 | 2,054 | 1 |
| spz | 87 | 14,636 | 14,636 | 0 |
| rps | 8 | 1,184 | 1,184 | 0 |
| atr | 1 | 364 | 364 | 0 |
| gam | 1 | 245 | 245 | 0 |
| plr | 11 | 11 | 11 | 0 |
| rmt | 52 | 0 | 0 | 0 |

Which files are compressed doesn't follow from what would save space:
every `.bsp`, `.mdl` and `.lwv` is, no `.png` or `.spz` is, and the
`.wav`, `.txt`, `.rvs` and `.lst` files are mixed. No compressed file is
bigger than it would be stored. How the packer chose isn't known: a list,
perhaps *(guessed)*. 241 groups of identical files hold 609 files and
repeat 15,884,849 bytes, and the 52 `.rmt` files are all empty. Nothing
in it is encrypted or obfuscated.

## Behaviour

- **Opening it.** The reader wraps the file in an MD5 stream once the
  header is read, reads the directory through it, then seeks to 20 bytes
  from the end and compares the digest there (0x10006ff7–0x10007069). It
  guards against damage only: nothing secret goes into it.
- **Looking a name up** ignores case: the folder tree compares names
  with a case-blind compare (0x1000a1f0, 0x10007b2c), and `/` and `\`
  both separate folders (0x100098a0).
- **Opening a file** (0x100083e0) seeks to its bytes and reads a window
  of them, through an inflating stream when it's compressed.
- **Loose files win.** `engine.dll`'s file open (0x43040a15–0x43040ab7)
  tries its search paths first, and asks the archive only when none of
  them has the file. How the paths are set up wasn't followed.

## In Reluva

Read by `AssetsArchive` (`src/engines/nightfire/formats/assets.cpp`), a
`reluva::Archive`. Only the directory is kept in memory; a file is read,
and inflated, when it's asked for, and must come to its size exactly
with a sound Adler-32. Names are looked up as the game does, in any case
and with either separator.

`reluva-tool nightfire archive-list` lists its files, `archive-extract`
writes them to a folder (refusing a name that would land outside it),
and `archive-check` reads and inflates every one, then gives the counts
and a checksum of their contents. Each takes the archive, an install or
its `bond/` folder.

**The game's files** as the engine finds them are `openGameFiles`
(`src/engines/nightfire/game_files.cpp`): a search set with every loose
file under `bond/` first, then the archive's, or the loose files alone
when there's no archive. The loose ones are all of `bond/`, the archive
and the game's DLLs among them, as the game's own search paths would
find them, with nothing left out: in a retail 1.0 install none of its 93
loose files has the name of one in the archive, so nothing the game asks
the archive for is hidden by them *(confirmed)*.

Opening it checks more than the game's reader is known to:

- **The header** is 1, 3, and **the trailer** says 16 and holds the
  directory's MD5, as the game's reader requires.
- **Every bound** of the directory: no name past the end of the file or
  into the trailer, none longer than 255 characters, none empty for a
  folder, and none that is `.` or `..` or holds `/`, `\` or a 0; folders
  at most 32 deep; a compressed flag of 0 or 1; a stored file's two sizes
  the same; a compressed file not claiming more than deflate could make
  of it (1,032 times its stored size); no file's bytes past the trailer;
  and the stored sizes adding up exactly to where the trailer starts.
- **Each folder's name pool** is the sum its files' names need, as in all
  126 of the retail archive's folders. Whether the game's reader checks
  it wasn't followed.
- **Two files of one name** in different cases, which the retail archive
  hasn't: the first is the one found.

## Sources and checks

- **Where the facts come from:** `Streams.dll`'s reader, at the
  addresses given, and `engine.dll`'s calls to it; the retail 1.0
  archive itself. The working notes are in
  [research/archive.md](../research/archive.md).
- **How it was checked:** a survey script
  ([`nf_archive.py`](../../../../tools/nightfire-re/README.md)) parsed the
  retail archive's whole directory, unpacked every file to its size,
  and found the sizes adding up to the trailer exactly and the digest
  matching; Reluva's reader did the same (`reluva-tool nightfire
  archive-check`), giving the counts above, and `archive-extract` wrote
  the same bytes as the script for every file. The
  unit tests (`nightfire.unit.archive`) check it on archives built in
  the test.

## Open questions

- What the header's 1 and 3 stand for.
- How the packer chose which files to compress.
- Which of two names differing only in case the game would find.

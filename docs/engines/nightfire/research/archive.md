# James Bond 007: Nightfire: the assets.007 archive

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

`bond/assets.007` (484,612,793 bytes) holds all the game's data but its
movies, music and program files. The layout is from `Streams.dll`'s
reader, and checked on the whole file with `nf_archive.py verify`: every
entry parses, unpacks to its size, and the sizes add up to the trailer
exactly. Addresses are `Streams.dll`'s at 0x10000000 unless another module
is named.

## Where the engine opens it

- `engine.dll` passes the name (0x430e8bb8) at 0x430412c7 to `Platform.dll`'s
  file stream, then makes the reader (0x43041305) and starts it
  (0x43041345). It keeps both at 0x43482570 and 0x43482574. If the file
  isn't there, both stay 0 and the engine goes on without it *(from the
  code)*.
- **Loose files win.** The engine's file open (0x43040a15–0x43040ab7) walks
  its search paths first, and asks the archive only when none has the file
  *(from the code; how the paths are set up wasn't followed)*. That fits the
  install, where the game DLLs, movies and music lie loose beside the
  archive, and the archive has an empty `movies` folder and a text file but
  no music in each music folder *(inferred)*.

## Layout

Little-endian u32s throughout, with no padding *(confirmed: the sizes add
up)*.

| Offset | Size | What |
|---|---|---|
| 0 | 8 | Two u32s, 1 and 3 |
| 8 | 258,900 | The directory: the root folder, recursively |
| 258,908 | 484,353,865 | Each file's stored bytes, back to back, in directory order |
| 484,612,773 | 4 | The digest's length, 16 |
| 484,612,777 | 16 | MD5 of bytes 8 to 258,907 |

- **The header.** The reader's start (0x10006ce0) needs exactly 1 and 3
  (0x10006f10, 0x10006f1b) and fails otherwise. What the numbers mean is
  *guessed* (a version?).
- **The digest.** The reader wraps the stream in an MD5 stream once the
  header is read, reads the directory, then seeks to 20 bytes from the end
  and compares (0x10006ff7–0x10007069). This file's is
  `a36fb1a32ccfd1b655078e558e3019ce`, which `nf_archive.py` works out
  again. It is a check against damage: nothing secret goes into it.

**A folder** (read by 0x10008aa0):

| Field | Type | Notes |
|---|---|---|
| name length, name | u32, chars | No NUL; the root is `ROOT` |
| child count | u32 | |
| name pool | u32 | The sum of (name length + 1) over its files *(confirmed in all 126 folders)* |
| files | records | Until a name length of 0 |
| children | folders | Depth first |

**A file record:** u32 name length (0 ends the list), the name, a u8
compressed flag, u32 unpacked size, u32 stored size: 13 bytes and the name.
There is no offset: the reader keeps a running count from 0 (0x1000905f),
adds each stored size, and at the end adds where the directory ends
(0x1000a140). So the data is each folder's own files in order, then its
folders *(from the code; confirmed by the file)*.

**Compression.** A compressed entry is one zlib stream, with its header:
`Streams.dll` imports `inflateInit_`, and all 2,888 compressed entries
start `78 9c`, unpack to their size and have a sound Adler-32 with nothing
after it *(confirmed)*. The rest (5,507) are stored. Opening an entry
(0x100083e0) seeks to it and reads a window of it, through an inflating
stream when it's compressed.

**Names.** ASCII, at most 42 characters, 58 for a path; the reader's limit
is 255. Lookup ignores case: the folder tree compares with a case-blind
compare (0x1000a1f0, 0x10007b2c), and both `/` and `\` separate (0x100098a0)
*(from the code)*. In every folder, file names and folder names are each in
case-blind order; 38 of those lists aren't in byte order *(confirmed)*.

## What it holds

126 folders, at most 4 deep; 8,395 files, 916,139,456 bytes unpacked.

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
| atr, gam | 1 each | 609 | 609 | 0 |
| plr | 11 | 11 | 11 | 0 |
| rmt | 52 | 0 | 0 | 0 |

The top folders: `gui` (395 files), `maps` (150), `materials` (228),
`models` (1,875), `movies` (empty), `sound` (1,894), `sprites` (366) and
`textures` (3,458), with 29 files at the root. The formats are in
[bsp.md](bsp.md) and [formats.md](formats.md).

- **Which files are compressed** doesn't follow from what saves space: every
  `.bsp`, `.mdl` and `.lwv` is, no `.png` or `.spz` is, and `.wav`, `.txt`,
  `.rvs` and `.lst` are mixed. No compressed entry is bigger than its
  source. How the packer chose is *guessed* (a list).
- **Letter case varies:** 2,285 paths have capitals, `.PNG` is the only
  capital extension, and no two paths differ only in case.
- **Names with spaces** and copies' leftovers (a "Copy of" prefix, a space
  before the dot) occur in a few textures and one sprite.
- **Duplicates:** 241 groups of identical files, 609 files, 15,884,849
  bytes repeated. The 52 `.rmt` files are all empty.
- **One `.png` isn't a PNG** (see [formats.md](formats.md)).
- There is **no encryption or obfuscation** anywhere.

## For a reader

Header (1, 3); the directory (about 259 KB) read once; an entry is a seek
and, if compressed, one inflate of known size. Case-blind lookup, loose
files over the archive. Tests can build tiny archives: a two-level tree,
one stored and one compressed entry, and the MD5 trailer, with a bad
digest, a bad header and a name running past the end as the failures.

# James Bond 007: Nightfire: the discs, the install and their signatures

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From a retail 1.0 English install, an image of each disc and both discs'
descriptors, with `signatures.py`, `mds_dump.py` and `iso_list.py`.
SafeDisc's files are known here by name, size and hash only.

## The install

125 files, 1,198,112,925 bytes *(confirmed)*:

| Part | Files | Bytes |
|---|---:|---:|
| The program: the DLLs, `Bond.exe`, the game and client DLLs, an icon | 20 | 7,465,919 |
| SafeDisc: `Secdrv.sys`, `DrvMgt.dll`, `00000000.016`, `00000000.256` | 4 | 1,111,392 |
| Wise's uninstaller and its log | 2 | 167,862 |
| `EA Support/` | 8 | 2,282,097 |
| `bond/assets.007` | 1 | 484,612,793 |
| Front-end movies, `bond/movies/` | 6 | 38,356,494 |
| Mission movies, `bond/movies/` (also on disc 2) | 35 | 629,323,508 |
| Music, `bond/sound/music/mission/` | 49 | 34,792,860 |

The install has no `sierra.inf`, so `engine.dll` reports itself as patch
version 1.0.0.0 (see [modules.md](modules.md)). The help file in
`EA Support/` is named for US English; whether this copy is the US or
the European build is open.

## Signatures

Reluva's rule: the MD5 of a file's first 5000 bytes, and its size. A PE
file's first 5000 bytes include its link time, and the archive's its
header and the start of its directory, so a rebuilt file differs.

| File | MD5 of the first 5000 bytes | Size | MD5 of the whole file |
|---|---|---:|---|
| `engine.dll` | `3a4b749e458ab7be25e2229c323cfe2e` | 1,273,856 | `7316b407574f9a6a83ccdfa9f21444b3` |
| `bond/dlls/game.dll` | `37935962d917807a817bf4b92e231b8c` | 1,560,576 | `c6f694a99b414b9f3ac00410c9dd94d8` |
| `bond/cl_dlls/client.dll` | `48ac138394fdf7fb26b135cc2924605e` | 708,608 | `b015d37757a39c725df056a678ff2cbc` |
| `bond/assets.007` | `dcde817196271f1afeb8f282e3eec64e` | 484,612,793 | `17905f149187322583a4e104dff4ea08` |
| `RenderD3D.dll` | `781f3fd67102fd390fcedeb9402921a6` | 684,032 | `a41fe704f1c3bb8b3f15a1325dd34934` |
| `Platform.dll` | `5357d0ea6a0cf7bbe412f961a4646fb1` | 200,789 | `05c58ad8c2a88c436630aba11e4fdd97` |
| `GUI.dll` | `918f39c4a57184cf19b0f1be6fc7f9a8` | 221,184 | `2f36160acdcb36595a31410947c912a3` |
| `Streams.dll` | `33ec5e965398d6b1658dc08b5ef79411` | 143,432 | `607637f479e276c31c25a084e994fa6e` |
| `Audio.dll` | `c3c51540dd048cdd6f8fed03cfa1ae0b` | 114,688 | `4b69820b6454b256e662157812883934` |
| `EA Support/readme.txt` | `291ce87b7cbd23f40a54f374483a08fe` | 14,208 | `1eed5b35c0e4df7d3f4e092d5585ebe8` |

- **Detection** keys on the first four: the plain modules and the archive.
  `Bond.exe` is only SafeDisc's wrapper of the launcher, and Reluva doesn't
  run it, so it's never used to detect.
- **`Bond.exe`** (885,276 bytes) isn't hashed at all, whole or in part.
  Its `.text` starts at file offset 0x1000, right after its headers, so
  even a signature's first 5000 bytes would reach into its encrypted
  code. Only its name and size are recorded.
- **The readme's** title line, its second, gives the game's name.

SafeDisc's files, by name, size and hash only:

| File | MD5 of the first 5000 bytes | Size | MD5 of the whole file |
|---|---|---:|---|
| `Secdrv.sys` | `14e8395a167f07a526632cc7c0dff8f6` | 12,464 | `890cada2ab7acf53a5f9cce7515522a2` |
| `DrvMgt.dll` | `99343d91c13bfe9be06c283af72ef28c` | 23,552 | `cfac34e9b742612844204f42fe76baa4` |
| `00000000.016` | `4aa0c8ae120dd5dd8397139ce08b1d94` | 153,720 | `6ab64d2274f7df42b7c7ecc16c0670bc` |
| `00000000.256` | `daf536cb743ec015882397ea4097996b` | 921,656 | `4218a976da3b14459281df262a594ed6` |
| disc 2's `00000001.TMP` | `2199535d195008f719ede4b714910f54` | 2,048 | the same |
| disc 2's `00000002.TMP` | `6bf95a48f366bdf8af3a198c7b723c77` | 317,440 | `9d08683dfdf718e66583c7dfa474b855` |
| disc 1's `00000001.TMP` | `a45c09ec68f3beb199f7edb72cabb912` | 2,048 | the same |
| disc 1's `00000002.TMP` | `6bf95a48f366bdf8af3a198c7b723c77` | 317,440 | `9d08683dfdf718e66583c7dfa474b855`, disc 2's |

## The discs' descriptors

Both discs came as Alcohol 120% descriptors (`.mds`, 496 bytes each),
each with its image. The layout follows a public description of the
format, the comments in `src/mds.rs` of the iso9660-forensic crate,
version 0.4.0 (MIT), which restate libmirage's image-mds
(GPL-2.0-or-later); it was read in December 2026, only as a guide
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#sources)), and
checked on both files: each lead-out converts to its session's end, and
each disc's track length × 2048 is its image's size exactly *(confirmed
for these two)*.

Disc 2's descriptor, as an example:

| Offset | Field | Disc 2 |
|---|---|---|
| 0x10 | version | 1.5 |
| 0x12 | medium type | 1 |
| 0x14 | sessions | 1 |
| 0x1a, 0x24 | BCA length, offset | 0, 0 |
| 0x50 | session blocks | 0x60 |
| 0x54 | DPM offset | 0 (none) |
| 0x60 | session sectors | −150 to 307,496 |
| 0x6a, 0x6b | blocks, lead-in blocks | 4, 3 |
| 0x120 | lead-out | 68:21:71 (307,496) |
| 0x170 | track 1: mode, subchannel, ADR and control | 0x02, 0, 0x14 |
| 0x180 | sector size | 2048 |
| 0x194, 0x198 | first sector, its offset in the image | 0, 0 |
| 0x1c0 | pregap, length | 150, 307,496 |
| 0x1e0 | the image's name, UTF-16 | `*.mdf` |

Disc 1's descriptor has the same values except its lengths, which are
its image's. So each image is one Mode 1 data track of bare 2048-byte
sectors from byte 0: in effect an ISO. Neither descriptor keeps
subchannel, DPM or BCA data, so nothing of SafeDisc's physical marks is
in them, and they can't identify the retail disc *(inferred)*.

## Disc 2's file system

Primary volume descriptors at sectors 16 and 17 (the same one twice),
Joliet at 18, the terminator at 19. Each tree has 3 folders and 39 files,
629,646,359 bytes:

- the 35 mission movies under `Nightfire/bond/movies/`, byte for byte the
  installed copies *(confirmed)*;
- SafeDisc's two `.TMP` files (above);
- `autorun.inf` (101 bytes) and `bond.ico` (3,262 bytes).

The primary tree's names are 8.3 (`NIGHTF~1`, `M1_DRA~1.AVI`); only
Joliet has the real names, so an import has to read Joliet.

| File | MD5 of the first 5000 bytes | Size |
|---|---|---:|
| `Nightfire/bond/movies/m1_intro.avi` | `1dc58f329954d42c9c7f8b27a6448bf1` | 77,484,162 |
| `Nightfire/bond/movies/m9_outro.avi` | `bf26992c720fb2e38170910f2f3423e4` | 34,114,412 |
| `autorun.inf` | `5f0ca274d7dbdf30078729441de62cce` | 101 |

The disc mirrors the install's own folders, so setup copies the movies
straight off it *(inferred)*; `Bond.exe`'s strings point to it asking for
disc 2 when they aren't installed (see [modules.md](modules.md)).

## Disc 1's file system

From an image of disc 1. As on disc 2, the primary volume descriptor is
at sectors 16 and 17, Joliet at 18 and the terminator at 19. The folders
the import reads (`Nightfire/`, `Support/EA Support/`) and `setup.exe`
beside them are taken to be the pressed disc's, as their files match a
retail 1.0 install's *(inferred)*.

| Folder | Files | Bytes |
|---|---:|---:|
| `Nightfire/`: the 16 loose modules and `gamespy.ico`, the two game DLLs, `bond/assets.007`, 6 front-end movies, 49 music tracks | 75 | 564,342,790 |
| `Support/`: 3 loose files, `DirectX81b/` (9), `EA Support/` (8) | 20 | 35,094,232 |
| The top: `setup.exe`, `wisemutx.dll`, the two `.TMP` files, `autorun.inf`, `bond.ico` | 6 | 27,384,630 |

- **`Nightfire/`** is the install's own layout: each of its 75 files is
  byte for byte the install's file at the same path *(confirmed, every
  file's MD5)*. It has no `Bond.exe`, no SafeDisc file, no uninstaller
  or log, no `EA Support/` and no mission movie.
- **`Support/EA Support/`** has the install's 8 files, byte for byte; the
  readme's MD5 is `1eed5b35c0e4df7d3f4e092d5585ebe8`, as above
  *(confirmed)*.
- **`setup.exe`** (27,020,803 bytes) is the Wise setup, beside Wise's
  `wisemutx.dll` (40,960 bytes), and installs `Bond.exe` and SafeDisc's
  four files, which the install has and the disc's game folder doesn't
  *(inferred)*.
- **The `.TMP` files** are SafeDisc's, as on disc 2 (above):
  `00000002.TMP` is disc 2's, byte for byte, and `00000001.TMP` differs.
  `autorun.inf` is 117 bytes, and `bond.ico` is disc 2's.

So disc 1's `Nightfire/` and readme, with disc 2's movies, make every
file Reluva needs without running the setup. The mission movies (629 MB)
couldn't fit on disc 1 beside the rest, so an install that left them on
disc 2 needs disc 2 to play them.

## Later releases

Published
([MI6-HQ](https://www.mi6-hq.com/sections/articles/gaming_nightfire_patch1?id=0110),
13 February 2003): patch 1.1, about 11 MB, fixes the AI and gadgets,
changes the US build's ammunition limits, and adds two multiplayer maps
and an official dedicated server.
No 1.1 install has been seen, so its signatures are unknown; it will likely
differ in the three game DLLs, and may bring a `sierra.inf` with its
version *(guessed)*.

**Seen later** (December 2026): the official 1.1 patch's installer and
the demo's, each a Wise installer. Their files were unpacked into a
scratch folder, and each program among them was read only to the end of
its section table. Which file is which follows from the order of the
names in each installer's script *(inferred)*.

- **The 1.1 patch** (11,696,453 bytes; 17 streams, Reluva's Wise reader
  takes it). Its `Bond.exe` (885,278 bytes) has `stxt774` and `stxt371`
  after `.rsrc`, as 1.0's has: SafeDisc wraps it too. Its `Bond_ded.exe`
  (102,400 bytes), the dedicated server's launcher, has only `.text`,
  `.rdata`, `.data` and `.rsrc`: it's plain. The patch also replaces
  `gui.dll` (221,184 bytes), `engine.dll` (1,273,856 bytes), the two game
  DLLs and some of `bond/`'s loose files, among them two maps
  (`dm_istanbul` and `ctf_space_station`).
- **The demo** (154,052,426 bytes). Its installer is a later Wise layout
  that Reluva's reader doesn't take: the streams start at 0x3abf, end to
  end, each a raw deflate stream and its CRC-32, as in the patch's. The
  first 48 were followed; the 48th's CRC doesn't match, and the next
  doesn't start where it ends, so how the rest is stored is still to be
  found. Its `Bond.exe` (94,208 bytes) has only
  `.text`, `.rdata`, `.data` and `.rsrc`: it's plain, with no SafeDisc
  section. Its script names 1.0's modules but `GbxRuntime.dll`,
  `d3dx8d.dll` and `msvcrt.dll`, and no SafeDisc file; its `engine.dll`
  is 1,306,624 bytes, and its `GUI.dll` is the size of 1.1's.

# Knights of the Old Republic: the CDs and the install

> **Status:** partial · **Code:** `src/engines/odyssey/kotor/game_ini.cpp` · **Checked on:** US 1.0, the four CD images (every sector's header, both file trees, the setup's header and five volumes read inside them, and all 15,459 of the game's files inflated from them) and the installed folder (its 15,459 files hashed) · **Confidence:** confirmed unless marked

## Overview

The game comes on four CDs and is installed whole. The setup has one
group for the game, of 15,459 files and 3,676,551,599 bytes, and puts all
of it on the disk: the installed folder holds exactly that group, every
file of the same size and MD5 as the setup's header gives. Nothing the
game reads stays on the CDs, and its troubleshooting guide says it "does
not access the CD during play". Disc 1 is the Play Disc: the same guide
tells the player to wait for its "disc authentication" after the program
starts, and sends problems to SecuROM's support.

The install looked at has never been run: it holds what setup wrote and
nothing more.

## Layout

### The discs

Each image is a `.bin` of one data track, MODE1/2352, with a `.cue`: no
audio track and no subchannel. Every sector's sync and address are right,
and the 152 sectors after each file system hold nothing. An ISO 9660
tree with 8.3 names (`ACR_0001.EXE`, `KOT_000A.RTF`) and a Joliet tree
(escape `%/@`) with the long names point at the same extents. All four
were made on 8 November 2003 (UTC−8), by "STOMP RECORDNOW MAX - BUILD
4.5.000", the application the volumes name.

| Disc | Label | Sectors | Holds |
|---|---|---|---|
| 1, the Play Disc | `KOTOR_1` | 333,993 | `data1.hdr`, `data1.cab` and `data2.cab`; the setup (`Setup.exe`, `Setup.ini`, `setup.inx`, `ikernel.ex_`, `layout.bin`, `setup.bmp`); the readme, the troubleshooting guide and the EULA; `AcroReader51_ENU.exe`, an installer in InstallShield's PackageForTheWeb, of Acrobat Reader 5.1 by its name *(inferred)* |
| 2 | `KOTOR_2` | 333,996 | `data3.cab` |
| 3 | `KOTOR_3` | 333,996 | `data4.cab` |
| 4 | `KOTOR_4` | 247,745 | `data5.cab`; DirectX 9.0b, ten files in `Extras/DirectX/` (`dxsetup.exe` is version 4.09.00.0902) |

Every disc also has an autorun: `autorun.exe` (BioWare's, version
1.0.0.10, the same file on all four), `autorun.inf`, and six pictures and
sounds in `data/`, five of which are the install's `launcher/` files. The
four `autorun.inf` differ only in their `[Disk]` section (`Disk=1` to
`4`); each asks for "Disc 1 - Play Disc".

| Disc | MD5 of the `.bin` |
|---|---|
| 1 | 3c7e62a4d1a77054cf872a48808762a1 |
| 2 | fbf3f039e9c354f6b6252d4d6231f612 |
| 3 | bbcdb5c3dc93645d0fcaedec28bf4635 |
| 4 | a951ea64b78ed0128ce3ea1ca410ad22 |

### The setup

InstallShield 6.31: `Setup.exe` is its Setup Launcher, version
6.31.100.1190, and `setup.inx` a compiled InstallScript, which starts
`aLuZ` and names `InstallShield\engine\6\Intel 32\`. `ikernel.ex_` is
SZDD-compressed. `Setup.ini` names the product, its GUID
(2A9A40C7-6670-4D5F-8F41-D12E2E08B48B) and one language, English
(0x0009).

The header, `data1.hdr` (1,689,682 bytes, MD5
ec8c9b0ba198ea7ce8ce083fde624134), and the five volumes' headers are laid
out as [installshield.md](../../../../../common/installshield.md)
describes version 7's, but for their version word: 0x0100600c, with 6 in
bits 12–15. Reluva's reader (`readInstallShieldCabinet`, in
`src/common/installshield.cpp`) takes a 6 there as well as a 7.

| What | Here |
|---|---|
| The cab descriptor | At 0x200; the file table 0x1d0a bytes after it |
| Folders | 587 |
| Entries | 15,488, of 0x57 bytes |
| File groups | 16, one to a slot, of the 71 |

| Flags | Entries | What |
|---|---|---|
| 4 | 15,475 | Compressed |
| 5 | 3 | Compressed, running on into the next volume |
| 12 | 3 | No file |
| 0 | 7 | Stored: setup's own files, which also lie loose on disc 1 |

The link flags take three values: 1 (162 entries), 2 (162) and 3 (104).
Flag 1 is as Reluva's page has it: the file has an earlier entry's data,
named at +76. Flag 2 is the other way: a later entry has this one's data,
named at +80. Every +76 names an entry with flag 2, and every +80 one with
flag 1, so they make chains; the longest is 56 links, and Reluva's reader
follows up to 64.

One group, `SWCABS US` (entries 27 to 15,487), is the game: 15,459 files,
with two entries more that have none. The other 15 groups
(`<Support>…`, `<Engine>…`, `<Disk1>…`) hold setup's own 26 files: its
engine and libraries, its strings, and a second copy of the four
documents.

### The volumes

| Volume | Disc | Bytes | Entries, by its header | The data of |
|---|---|---|---|---|
| `data1.cab` | 1 | 5,837,779 | 0–21 | Setup's own files |
| `data2.cab` | 1 | 663,173,120 | 21–440 | 413 of the game's files: the ten in its folder's root, the 26 BIFs, the install's docs folder, `launcher`, `lips`, `miles`, `modules`; the start of `movies/01a.bik` |
| `data3.cab` | 2 | 681,574,400 | 440–613 | 172: the rest of `01a.bik` and the other 62 films, `Override`, `rims`, and 23 pieces of `streammusic`, the last of them running on |
| `data4.cab` | 3 | 681,574,400 | 613–12,760 | 12,162: the other 96 pieces of `streammusic`, `streamsounds`, and 11,096 voices of `streamwaves`, the last running on |
| `data5.cab` | 4 | 468,758,839 | 12,760–15,487 | 2,712: the other 2,703 voices, `TexturePacks`, `utils` |

Three files run on from one disc to the next:

| File | Bytes | Packed, on the first disc and the next |
|---|---|---|
| `movies/01a.bik` | 42,101,388 | 38,688,097 on disc 1, 3,043,748 on disc 2 |
| `streammusic/57.wav` | 7,516,116 | 7,147,753 on disc 2, 316,535 on disc 3 |
| `streamwaves/m35aa/juha11/NM35AAJUHA11051_.wav` | 49,306 | 28,472 on disc 3, 20,178 on disc 4 |

And 15 voices on disc 4's volume are links to data on disc 3's: 12 of the
17 in `streamwaves/m40ad/swoo02/` and 3 of the 8 in
`streamwaves/m41aa/star03/` have the data of voices in
`streamwaves/m12aa/`.

### The install

| Folder | Files | Bytes | What |
|---|---|---|---|
| The root | 10 | 15,357,783 | `swkotor.exe`, the program ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-program)); `chitin.key` ([key.md](key.md)); `dialog.tlk` ([tlk.md](tlk.md)); `swkotor.ini`; `launcher.exe` (1.0.0.11), `swconfig.exe` (1.0.0.1, the settings program) and `swupdate.exe` (1.02, the updater); `binkw32.dll` (Bink 1.5v), `Mss32.dll` (Miles Sound System 6.5e) and `Patchw32.dll` (RTPatch 6.50) |
| `data` | 26 | 1,316,112,080 | The BIF archives ([key.md](key.md)); `models.bif` alone is 954,052,730 |
| `modules` | 234 | 72,465,113 | The areas, a pair of RIM archives each ([rim.md](rim.md)) |
| `lips` | 123 | 5,625,868 | Lip-sync, in MOD archives ([erf.md](erf.md)) |
| `rims` | 12 | 39,034,549 | What the areas share, in RIM archives |
| `TexturePacks` | 4 | 672,407,587 | The textures, in ERF archives |
| `Override` | 75 | 3,287,400 | Textures (`.tpc`) |
| `movies` | 63 | 676,538,564 | The films ([movies.md](movies.md)) |
| `streamwaves` | 13,799 | 548,135,774 | The voices ([sounds.md](sounds.md)): 489 at its top, 13,310 in 568 folders two deep |
| `streammusic` | 119 | 199,468,577 | Music and ambient loops |
| `streamsounds` | 970 | 117,658,824 | Characters' and creatures' cries, and other sounds |
| The install's docs folder | 4 | 5,259,814 | `KotOR Manual.pdf`, `ReadMe-KotOR.txt`, `KotOR Troubleshooting.rtf`, `EULA.txt`: the same files as disc 1's three loose ones, and the manual, which is only in the volumes |
| `launcher` | 8 | 3,210,498 | The launcher's pictures (`swlauncher.bmp`, `swloader.bmp`, three for its buttons) and sounds, and `launcher.ini` |
| `miles` | 7 | 1,111,040 | Miles' providers (three `.m3d`, two `.asi`, one `.flt`), and a copy of `Mss32.dll` |
| `utils` | 5 | 878,128 | `requirements.ini`, `language.ini`, `updaterconfig.txt`, `swstub.exe`, and `swupdateskins/updaterbkgnd1.bmp` |
| In all | 15,459 | 3,676,551,599 | |

### Which files tell the release apart

| File | Bytes | MD5 |
|---|---|---|
| `swkotor.exe` | 5,513,216 | e9b3fefbb3f204254d5208afb5519481 |
| `chitin.key` | 569,239 | 46e33d68320eb3e9aa28cccc5258a23b |
| `dialog.tlk` | 5,384,104 | 026baa2996543d1341f20f1b70b9aef1 |

Reluva's detection hashes each file's first 5,000 bytes, as every
engine's does: `swkotor.exe`'s are 45e8c8e1c029df5ab2ca945e64a98bb0,
`chitin.key`'s c96db67163b55cc1548fb86278e7fc28 and `dialog.tlk`'s
cacacd2ab8f7b4f6f0702efd13b2cf6a.

`swkotor.exe`'s version resource says 1, 0, 0, 0, with the private build
514058, and it was linked on 7 November 2003. `utils/updaterconfig.txt`
says `Version = 1.00`. None of the 58 files on the CDs is a patch.

### The ini files

- **`swkotor.ini`** (1,560 bytes) is as setup installs it: 78 keys in six
  sections. `[Sound Options]` (12) has the four volumes (music, voices,
  effects, films) and `EAX=3`; `[Game Options]` 23; `[Movies Shown]` 11,
  `Movie 0` to `Movie10`, all 0; `[Alias]` 14, the folders by name (`HD0`,
  `OVERRIDE`, `MODULES`, `STREAMMUSIC`, `STREAMWAVES`, `TEXTUREPACKS`, and
  `SAVES`, `CURRENTGAME`, `TEMP`, `TEMPCLIENT`, `LOGS` and three vaults,
  `LOCALVAULT`, `DMVAULT` and `SERVERVAULT`); `[Graphics Options]` 12,
  among them `Texture Quality=2` and `FullScreen=1`;
  `[Autopause Options]` 6. It has no size for the screen. The program
  also holds names of keys the file doesn't have, such as `RefreshRate`
  (0x7462dc), `AllowWindowedMode` (0x746620) and
  `Disable Vertex Buffer Objects` (0x735688) *(from the code)*.
- **How the program reads `swkotor.ini`:** with its own reader, not
  Windows' (0x5e72e0) *(from the code)*. It calls 0x6f6ca9 with a
  0x200-byte buffer for each line (0x5e73c9, 0x5e743d, 0x5e74a9)
  *(from the code)*. That call is `fgets`, by its arguments, in the
  runtime's encrypted pages, so a line is read up to 511 characters, a
  longer one in pieces, each read as a line *(inferred)*. Each line is
  kept up to its first NUL, so one with a NUL loses the rest, its line
  feed too (0x5e1d10 at 0x5e741c and 0x5e7496) *(from the code)*. A
  line starting `[` starts a section, which takes the lines up to the
  next such line (0x5e7453); any other line it meets between sections
  starts one with no lines (0x5e73e0, 0x5e742d) *(from the code)*.
- **The file is read as text.** Its name and "r" (0x738c5c) are passed
  to 0x6f55dd *(from the code)*, which is `fopen` by its arguments, in
  the encrypted pages of the C runtime of Visual C++
  ([what built it](../REVERSE_ENGINEERING.md#what-built-it))
  *(inferred)*. Microsoft
  documents "r" as text mode unless `_fmode` is set otherwise, and text
  mode as reading a CRLF as LF and ending the file at a CTRL+Z (`fopen`,
  `fseek`) *(published)*. The game's runtime, of 2002, is taken to do the
  same, with `_fmode` left as it is *(inferred)*.
- **The next section's line is read again.** The reader goes back by
  that line's length to its first NUL and one more, from where it is,
  and reads on (0x5e74bd to 0x5e74d6) *(from the code)*. The call is in
  the runtime's encrypted pages (0x6f6359); it's `fseek` from the
  current place, by its arguments *(inferred)*. The length counts a CRLF
  as one byte, and a seek in the file's bytes counts it as two. That's
  the whole line when it ends CRLF and holds no NUL, as each of the
  shipped file's does *(inferred)*.
- **Other lines land elsewhere.** Microsoft's documentation of `fseek`
  promises a seek in text mode only by 0, or to a place `ftell` gave
  *(published)*. If the seek is in the file's bytes, an LF line is gone
  back over one byte more, so the line feed before it is read as a line
  of its own *(guessed)*. So is a section's line that is a 511-character
  piece starting a line, with no line feed of its own *(guessed)*. A
  line with a NUL lands inside itself, and an LF line or a piece
  straight after a piece lands on that piece's last character, read with
  the line as one that doesn't start `[`: the section is lost in all
  three, `[B]<NUL>junk`'s and that of an LF `[B]` or a `[B]` piece after
  a piece *(guessed)*.
- **A section's name** is the text after its first `[` up to its first
  `]`, matched with case kept, and only the first section of the name is
  searched (0x5e7541 to 0x5e7670) *(from the code)*. A line cut to
  nothing has no name of its own: it's the bytes the reader's buffer
  holds from before (0x5e7541 to 0x5e7567) *(from the code)*.
- **A key** is the text before a line's first `=`, matched with case
  kept and no spaces trimmed; its value is all after that `=`, the line
  feed cut (0x5e75f0 to 0x5e76f8) *(from the code)*. A line that is the
  key with no `=` would have the program read its value from address 1
  (0x5e768e) *(inferred)*. The `[Alias]` keys name folders as
  [resources.md](resources.md#aliases) says.
- **`launcher/launcher.ini`**: 42 keys, the launcher's pictures, sounds,
  messages and four buttons. Its messages and the buttons' labels are
  numbers of strings in `dialog.tlk` (the labels 48280 to 48283). Each
  button's `up` picture is `mouseup.bmp`, which isn't in the folder;
  `mousenormal.bmp` is.
- **`utils/requirements.ini`**: 53 keys, each need with its message:
  Windows 98 to Server 2003; 1,000 MHz; 128 MB of memory for `Win4` and
  256 for `Win5`; 4,000 MB of disk to install, 200 MB once installed;
  32 MB of video memory, with hardware transform and lighting; OpenGL 1.4
  (1.3 on ATI's cards), not the `GDI Generic` renderer; DirectX 9.0b
  (4.9.0.902); and lists of the cards it accepts, from GeForce2 and
  Radeon 8500 on. They're the settings program's checks *(inferred)*.
  `Win4` is Windows 9x and `Win5` 2000 or later *(inferred)*.
- **`utils/language.ini`**: 6 keys, three error messages and their
  captions.
- **`utils/updaterconfig.txt`**: `[Version]` with `Version = 1.00`, and
  five empty sections.

### What the game writes

None of it is in the install, which has never been run: no saves and no
folders the program makes. What it would write, by the `[Alias]` section
and the program's strings *(inferred)*:

- saves in `saves` (`.\saves`, 0x745c58), each named by a number and a
  name (`SAVES:%06d - %s`, 0x73d4a0);
- the game in progress in `currentgame`, `tempclient` and `temp`
  *(guessed)*;
- `Logs\swcWarnings.txt` (0x74607c), `AR_ERROR.LOG` (0x739eb8) and
  screenshots, `snap%d.tga` (0x736dd8);
- `swkotor.ini` itself (`.\swkotor.ini`, 0x735628), as the options
  change.

The program's own list of folders (0x7459bc to 0x745d90) gives most as
`.\name` and `d:\name`; in place of the `d:\` form, `futuregame` and
`gameinprogress` have `z:\name`, `saves` has `u:\` and `downloads` `t:\`
*(from the code)*.
T, U and Z are the Xbox's drives, so the `d:\` forms are probably its
disc's, not a CD's *(inferred)*.

## In Reluva

`GameIni` (`src/engines/odyssey/kotor/game_ini.h`) reads `swkotor.ini`
as the program does, from its text, CRLF or LF: `Resources` takes the
`[Alias]` keys and `Texture Quality` from it
([resources.md](resources.md#in-reluva)). It keeps each line to its
first NUL, ends the file at a CTRL+Z, and goes back over the next
section's line as the program does, in the file's own bytes: where the
program's seek lands for an LF line, a NUL or a piece is a guess
([the ini files](#the-ini-files)). It differs from the program in two
places, neither met in the shipped file. A line that is a key with no
`=` is passed over, where the program would read its value from
address 1. A line cut to nothing by a NUL names no section, where the
program's name would be bytes left over. The rest of the ini isn't read
yet. `reluva-tool odyssey files <folder>` lists any folder's files, with
their sizes. `odyssey.unit.resources` checks the ini's reader.

The import (`src/engines/odyssey/kotor/import.h`) reads `data1.hdr` from
disc 1, the CD or a copy of its files, and takes the files of the group
that holds `swkotor.exe` and `chitin.key`, `SWCABS US`, as setup installs
them: setup's own groups are left out. It waits until every volume is
found, beside the header or on a disc added after. Setup's other work
isn't done: the registry keys its script names, and DirectX from disc 4
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)). Taken from
the four CDs' files, all 15,459 files are the install's, byte for byte
and name for name (`odyssey.gamedata.import`). A CD's image isn't read
yet: Reluva's cabinet reader reads files on disk only, until the reader
for images on the Battlefront engine's branch is merged.

Verify Game Files (`kotor::verifyGameFiles`, and `reluva-tool odyssey
verify <folder>`) checks the three files of
[the release](#which-files-tell-the-release-apart); opens the string
table and the key, and reads each BIF it names as the key names its
resources, so a BIF at fault is named, not the key; looks for
`rims/global.rim` and the four texture packs, which start-up opens
([resources.md](resources.md#the-order-of-search)), and for both RIMs of each
module; and opens every RIM, MOD and ERF in `modules`, `rims`, `lips`
and `TexturePacks`, reading each resource back. For the US 1.0 it also
counts those folders' archives against the
[install's](#the-install): 234, 12, 123 and 4, so a folder emptied is
found. The loose files (`Override`, the films and sounds) are only
looked for by the game as it needs them, and aren't checked.

## Sources and checks

- **Where the facts come from:** the four images and the installed folder.
  The images are laid out as ECMA-130 gives raw sectors, ECMA-119 the ISO
  9660 tree and Microsoft's Joliet specification the second tree, as
  [cd-images.md](../../../../../common/cd-images.md) describes; the
  cabinets as [installshield.md](../../../../../common/installshield.md)
  describes version 7's. The programs' versions are their version
  resources'.
- **Where the ini's reading comes from:** a disassembly of `swkotor.exe`
  at the addresses given, as
  [the working note](../research/search-order.md#aliases) sets out. What
  text mode does is Microsoft's documentation of its C runtime's `fopen`
  and `fseek`.
- **How it was checked:** with throwaway readers, run over every file: each
  image's sectors (sync, address and mode, not EDC or ECC), both its
  trees, and its files' MD5s; `data1.hdr` and the five volumes' headers
  read inside the images; every file of `SWCABS US` inflated from the
  volumes in the images, split and linked ones too, its size and MD5 the
  header's; and each installed file's size and MD5 against the header's.

## Open questions

- What setup writes to the registry. `setup.inx` names
  `SOFTWARE\BioWare\SW\KotoR` and `App Paths\swkotor.exe`, and the
  launcher, the settings program and the updater name the first; the
  values aren't known.
- Whether setup offers a choice of what to install: the groups'
  components weren't read.
- What the game writes, and where, once it's run.
- Where the ini's reader lands when it goes back over an LF line, a line
  with a NUL or a piece: the seek is in the runtime's encrypted pages,
  and Microsoft doesn't promise it in text mode
  ([the ini files](#the-ini-files)).

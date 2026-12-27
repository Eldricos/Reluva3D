# Star Trek: Legacy: the game's files

> **Status:** partial · **Code:** `src/engines/stlegacy/detection.cpp`, `src/engines/stlegacy/stlegacy.cpp`, `src/engines/stlegacy/game_files.cpp` · **Checked against:** the English DVD's image, a fresh install of it, and the patches 1.1 and 1.2 taken apart; nothing was run · **Confidence:** confirmed unless marked

## Overview

Where the game's files are, how the program finds one, how a release is
told apart, and what Reluva copies of them: the DVD's setup installs the whole game, and leaves
nothing on the disc, so an installed folder is all the game needs.

## How it works

### The install

The DVD's setup is InstallShield 11 over Windows Installer: the files are
packed in a Microsoft cabinet over two volumes (`Data1.cab`,
`Data11.cab`), named by the setup database's keys. It copies all 14,529
files, 3,384,646,953 bytes, into one folder: 25 files at its top, the
rest in 51 folders (18 at the top); nothing is optional
([research/disc-and-install.md](../research/disc-and-install.md#the-installed-tree)).
The install this page was checked on is a fresh one of the DVD: its files
are the setup database's File table exactly, byte for byte the cabinets'.

| Where | What |
|---|---|
| `Legacy.exe` | The game's program; its icon (one group of eight pictures, 16 and 32 pixels) |
| `NetworkManager.dll` | The game's network library: GameSpy and DirectPlay 8 |
| `db.pak` | The object definitions, packed ([research/data-files.md](../research/data-files.md)) |
| `binkw32.dll`, `d3dx9_27.dll`, `msvcp71.dll`, `msvcr71.dll`, `xinput9_1_0.dll` | Libraries beside the program: RAD's Bink and Microsoft's |
| `I AM AN ENGLISH FILE.txt` | 44 bytes, the setup's `EnglishOnly` component's one file, installed only for English (`ProductLanguage` 1033) |
| `Readme.txt` | The release notes of retail release 1.0, which the Start menu has a shortcut to |
| `license-enus.rtf` | Bethesda's licence agreement |
| `STLegacy_1.2_Notes.txt` | Patch 1.2's notes, put beside the program by the patch, by its File and Component tables; no patched install was seen *(inferred)* |
| `AI/`, `animations/`, `campaign/`, `M3D/`, `missions/`, `odf/`, `Shaders/`, `sol/`, `sounds/`, `Textures/`, `ui/` and six more | The game's data ([research/](../research/README.md)) |
| `DirectX/` | 40 files, 58,202,042 bytes: Microsoft's DirectX setup (`DXSETUP.exe` and its cabinets), which the setup runs after copying the game (its `DirectX` custom action); nothing of the game's |

No manual is on the DVD or in the install: the setup database's File table
has no PDF, HTML or help file. The strings are English only (the
`*_EN.xml` tables).

### Where the game looks

As `Legacy.exe` 1.0 does it *(from the code)*:

- **No disc.** The routine at `0x61efe0`, called once at start-up, marks
  each CD-ROM drive, and nothing reads the marks. Neither the program,
  `NetworkManager.dll` nor a mission DLL imports GetVolumeInformation,
  DeviceIoControl or an `mci` function, and no copy protection is on
  them.
- **The registry:** `0x478a40` reads HKLM `Software\Bethesda
  Softworks\Legacy\Settings` `ProductLanguage` (`EN`, as the setup
  writes it), making the key if it's missing.
- **The player's folder:** `STLSave` in My Documents (`0x4679ea`,
  `0x467a2d`), for saves and profiles; `config.cfg` and `myconfig.cfg` are
  read by bare name just before, from a folder not traced.
- The game's data is found from the folder it starts in, which the
  shortcut sets to the install *(inferred)*.

### Where the program finds a file

Two indexes of the install, made at start-up, find a file by its bare
name *(from the code)*:

- **The file system's** (LFileSystem, made at 0x652560): every file
  under the install, a folder's own files first, in the order Windows
  lists them, then each of its folders the same way, depth first,
  passing over those whose names start with `.` (0x6519d0). A name is
  looked up in any case (0x44fee0 hashes it in upper case), and the
  first file of it is taken (0x650d70). `db.pak` is opened this way.
  The order Windows lists a folder in is taken as NTFS's, by name
  without case *(inferred)*.
- **The item cache's** (0x628a90, 0x628c40): the files directly in each
  of 50 folders, in this order: `.`, `addon`, the eleven of `odf/`
  (`ships`, `commands`, `explosions`, `other`, `chunkgen`, `stations`,
  `special_weapons`, `weapons/phasers`, `weapons/photons`,
  `weapons/pulse`, `default fleets`), `misc`, `sol`, `animations`,
  `sounds/effects`, `sounds/music`, `objectives`, `timelines` (from a
  table at 0x751a48); then under `sounds/voiceover/` (`voiceover_de` in
  German) the voices' ten folders (0x751a20: `cineractive`, `ingame`,
  `captains` and seven below it) and the twenty again. Hidden and system
  files and folders aren't listed (0x6289b0). A name in two folders is
  the **first folder's**: each file goes at the end of its bucket's
  chain (0x628400), and the lookup takes the first (0x62eef0). Object
  definitions, maps and the like are found this way. One file can be
  added later with the later one winning (0x628460, from 0x628970);
  what calls it isn't traced.

### Telling releases apart

The version resource reads 43.0.0.0 in all three programs, so a release
is told only by its files. The signatures, as `reluva --hash` prints them:
the MD5 of the first 5,000 bytes, and the size. 1.1's and 1.2's files are
the ones in the patches' cabinets.

| Release | File | MD5 (first 5,000 bytes) | Bytes | Whole-file MD5 |
|---|---|---|---|---|
| 1.0 | `Legacy.exe` | `ba69137eba0564162f2423c8f58da575` | 3,592,192 | `14395a155509f6be878146da9852225a` |
| 1.1 | `Legacy.exe` | `b2dfae81f32f005ebdd31ec389fc3116` | 3,584,000 | `f3940a0a85eef4c737a41df16f899565` |
| 1.2 | `Legacy.exe` | `eb87e13e6fcba4f018afdad77a9f45d8` | 3,584,000 | `853616c05b540bf81afbd6e7b738d2f0` |
| 1.0, 1.1 | `NetworkManager.dll` | `c18b1c707dee93163cd975c7b3e1e829` | 335,872 | `a76019558cc249bd24d153111a0d99e9` |
| 1.2 | `NetworkManager.dll` | `b898dab051d2dd289cf9246946159c0a` | 278,528 | `6d72d1a97818d7d4fa16388d15fbc2bb` |
| all | `db.pak` | `4cdad12df4644099dd6f3957e2ed3e66` | 2,586,851 | `9411bd8f5df37415c2c21de845655531` |
| all | `I AM AN ENGLISH FILE.txt` | `ff6da2a496bc0d5566098c06ea6929dd` | 44 | the same |

- 1.1's and 1.2's programs have one size; their first 5,000 bytes differ
  in the headers (the time each was linked among them) and at the start
  of the code.
- **Patch 1.1** replaces `Legacy.exe`, `Input.map` and five files of
  `ui/`. **Patch 1.2** replaces those again, `NetworkManager.dll`, five
  effects in `Shaders/PostProcess/` and `Shaders/Warp.fx` (byte for byte
  1.0's), and adds `STLegacy_1.2_Notes.txt`. Every file a patch replaces
  is in the 1.0 install once, at the same path and in the same case
  ([research/disc-and-install.md](../research/disc-and-install.md#the-patches)).
  So a 1.1 install has 1.0's 14,529 files, and a 1.2 install 14,530; no
  install a patch made was seen *(inferred)*.
- No patch changes `db.pak`, a mission, a model, a texture or a sound.

### Editions not seen

- **German**, published by Ubisoft on 21 December 2006 *(published)*. The
  patches carry a German transform and an empty `GermanOnly` component, so
  its install may lack `I AM AN ENGLISH FILE.txt` *(guessed)*.
- **Direct2Drive's download:** patch 1.1 is said not to fit it
  *(published)*.

Their files' signatures are unknown.

## In Reluva

### Recognising it

`kReleases` in `src/engines/stlegacy/detection.cpp` holds English 1.0, 1.1
and 1.2, each by `Legacy.exe`, `NetworkManager.dll`, `db.pak` and
`I AM AN ENGLISH FILE.txt` (their sizes and the MD5s of their first 5,000
bytes): described as "Star Trek: Legacy (English 1.0)" and so on, in
English (`en`), with the version and language in the window title and the
library.

Any other folder holding `Legacy.exe`, `NetworkManager.dll` and `db.pak`,
in any case, is the game as an unknown release ("Star Trek: Legacy
(unknown release)", no language and no version), and only when no known
release matches: a half-patched folder, an edition not seen, a changed
file. It is added and imported all the same, never refused; the
description says it's unknown, and the import's notes say why. `Legacy.exe`
alone, a name other programs have too, isn't the game.

A known release whose files change once it's in the library keeps its
description there: the launcher takes a new one only in the same
language (`Launcher::launchTarget`), and an unknown release has none. Its
version goes from the library's columns, which read the files each time.

### Importing it

*Import Game...* (and `reluva-tool import`) on an installed folder, known
or unknown, copies every file but the top-level `DirectX/`, in any case,
with `addFolderToImport`: for 1.0, 14,489 files, 3,326,444,911 bytes. The
copy is found again as the same release. Reluva stands in for DirectX
([PLAN.md](../PLAN.md#decisions)), and the game doesn't read the folder
*(inferred)*, so nothing of the game's is left behind. Anything else put
in the folder, a copy of the DVD or its image say, is copied with it.

*Import Game...* (or *Add Game...*) on the DVD, a folder of its files,
a folder holding its image, or the image itself (`Star Trek Legacy.msi`
and `Data1.cab` found by name, in any case; in an image, by its Joliet
names where it has them, else by the primary volume's, which on the DVD
seen are the long names, against the standard) imports it as its setup
would install it, and nothing on the DVD is run
([disc-and-install.md](../research/disc-and-install.md)):

- The setup's database is read
  ([Windows Installer databases](../../../common/msi.md), in a
  [compound file](../../../common/compound-file.md)): every file of its
  `File` table under `INSTALLDIR`, at the path its component's folder
  and its long name give; then the `Media` table's cabinets, a set
  ([cabinets](../../../common/cabinet.md)): `Data1.cab` and `Data11.cab`,
  one folder going on from one into the next. Each file is the cabinet's
  of its `File` key, and must be its size.
- Every file but those in `DirectX/` (40, 58,202,042 bytes) is unpacked
  in the cabinets' order straight into the game's folder, a folder of the
  cabinet at a time, none held whole: for 1.0, 14,489 files, 3,326,444,911
  bytes, from the image in about a minute on a local disk.
- Components' conditions aren't weighed: `EnglishOnly`'s (`ProductLanguage`
  1033) holds on the English DVD, so `I AM AN ENGLISH FILE.txt` is
  imported, as the setup installs it
  ([disc-and-install.md](../research/disc-and-install.md#what-the-tables-say)).
- The database's `ProductCode` says it's English 1.0's; another's is
  imported as an unknown release, and said to be one. The import is found
  as English 1.0, and is byte for byte the install less `DirectX/`, by
  every path, size and MD5. The setup writes nothing else into the
  game's folder: no file of the install is the setup's own, nor one it
  changes. What it does outside it (a registry value, shortcuts, Windows
  Installer's records, DirectX) isn't done
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).

A DVD whose setup can't be read (a cabinet missing or damaged, a
database not read) gives a plan of no files, which can't be imported as
it is: its note says why, and to install the game with the DVD's own
setup, and *Add Installed Game...* adds the installed folder to it. A
cabinet damaged after the plan was made stops the import, and nothing of
it is left.

No patch is applied: the patches are LZX cabinets in a setup database in
an InstallShield 11 launcher, none of which Reluva reads yet. *Add Patch...*
isn't offered, and a patch given to `reluva-tool import -patch` is refused.
Patch the game on Windows first, then add or import its folder.

### Checking it

*Verify Game Files* finds a missing `Legacy.exe`, `NetworkManager.dll` or
`db.pak`, and nothing else. A known release's files, with
`I AM AN ENGLISH FILE.txt`, are checked by size and hash too, but they
always match, as that is how the release was found: a damaged or changed
one makes the folder an unknown release instead, whose files are checked
by name only, as a file unlike every release's may be another edition's.
So a damaged file shows in the description ("unknown release") and the
title (no version), not in the check. `reluva-tool stlegacy verify` runs
the same check.

The rest of the install waits for the setup database's own hashes, in
phase 6's second slice: an install holds no copy of the database, so
the hashes have to come with Reluva or the import. Its `MsiFileHash`
table has one for every file but the 24 the
database gives a version: 18 of them in `DirectX/`, which the import
leaves out, and of the game's own, `Legacy.exe` and the five libraries
beside it; `msiFileHashes` (`src/common/msi.h`) reads it, and 14,504 of
its MD5s are the install's files' (the other, an empty file's, is all
zeros). `reluva-tool stlegacy hashes` gives every file's MD5 and size.

### Reading the game's data

`stlegacy::GameFiles` (`src/engines/stlegacy/game_files.h`) is the
install as the program finds its files: the file system's order
(`files()`, `findByName()`), the item cache's (`findItem()`), a path in
any case (`find()`), `db.pak` loaded if there is one, and `config.cfg`
then `myconfig.cfg` read for `g_bUsePackFile`. `readOdf()` opens an
object definition from the pak or the loose files as the program would
([pak.md](../formats/pak.md#behaviour)). `findTexture()` finds a
texture by its name with each of `.dds`, `.mip`, `.tga`, `.bmp`, `.jpg`,
`.png` and `.dib` in turn (0x591330), and `findModel()` a model by its
name with `.M3D` added when it has none (0x56f200), both by
`findByName()`. Files are read as they are, none from a zip. The readers
of each kind, and the `reluva-tool stlegacy` commands that check every
file of it: [db.pak](../formats/pak.md), [object
definitions](../formats/odf.md), [C-like
settings](../formats/c-headers.md), [the sound
database](../formats/database.md), [`config.cfg`](../formats/config-cfg.md),
[the XML](../formats/xml.md), [sprite tables](../formats/spr.md),
[maps](../formats/sol.md) and [models](../formats/m3d.md).

## Sources and checks

- **Where the facts come from:** the DVD's image, its setup database's
  tables (File, Component, Directory, Media, Shortcut, CustomAction,
  MsiFileHash), and its cabinets, unpacked and compared with the install
  file by file; the patches' launchers, setup databases and cabinets,
  taken apart; `Legacy.exe` 1.0's code, by a linear disassembly, and the
  three programs' resources (their icons); all read
  by readers written for the first look and never run
  ([research/disc-and-install.md](../research/disc-and-install.md)). The
  German edition and Direct2Drive's download are from
  [PC Games](https://www.pcgames.de/Star-Trek-Legacy-Spiel-34883/)
  ([research/public-sources.md](../research/public-sources.md)).
- **How it was checked:** `reluva --hash` on the install and on folders
  made of it with each patch's files laid over it; `reluva --detect` and
  `reluva-tool import` on them, the DVD's files and its image; one import
  of the 1.0 install, and one of the DVD's image, compared with the
  install by `reluva-tool stlegacy hashes`; the unit suites and the
  game-files test ([TESTING.md](../TESTING.md)). Where files are found:
  `stlegacy.unit.data` on an install made in the test (a name in two
  item folders, a name in another case, the pak or the loose files), and
  the `data` step, whose every object definition, read from the loose
  files alone, gives the pak's keys.

## Open questions

- The German edition's and Direct2Drive's files, to add them as releases.
- What an install a patch made holds, beside the patch's files: whether
  the patches remove anything (their RemoveFile tables weren't read).
- Whether the DVD's setup runs under Wine, as a way to install it on Linux.

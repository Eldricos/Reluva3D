# Battleship: Surface Thunder: the game's files

> **Status:** partial · **Code:** `src/engines/surfacethunder/detection.cpp`, `src/engines/surfacethunder/surfacethunder.cpp` · **Checked against:** the English 1.0 CD and an install made from it by its setup · **Confidence:** confirmed unless marked

## Overview

Where the game's files are and what each is for, how the release is
told apart, and what an import copies: the program and its archives,
which setup installs from the CD's cabinet, and the movies and music,
which stay on the CD.

## How it works

### The CD and the install

Setup (InstallShield 5) takes the game's files out of the CD's cabinet,
`DATA1.HDR` and `DATA1.CAB`
([installshield.md](../../../common/installshield.md#version-5)): its
one file group, "Program Executable Files", holds the 15 files below and
an empty folder, `SavedGame`. The installed files are byte for byte the
cabinet's. The CD's `RESOURCE` folder isn't installed.

| File | Where | What |
|---|---|---|
| `Battleship2.exe` | install | The game's program (622,592 bytes): see [Its program](#its-program) |
| `binkw32.dll` | install | RAD's Bink player, for the movies |
| `Data.mgf` | install | The menus' screens, the ships' and missions' tuning, the AI's scripts (60 files) |
| `English.mgf` | install | The game's text (32 files) |
| `Fonts.MGF` | install | Its fonts (31) |
| `Maps.mgf` | install | The maps and their terrain (70 files) |
| `Objects.mgf` | install | The 3D models (422) |
| `Pics.mgf` | install | The menus' full-screen pictures (7) |
| `Sounds.mgf` | install | The sound effects (84) |
| `Sprites.mgf` | install | The HUD's and menus' sprites (74) |
| `ai.mgf` | install | The computer's state machines (381 files) |
| `classic.kef`, `ultimate.kef` | install | The keys of Classic and Arcade, as text the game reads *(inferred)* |
| `ReadMe.txt`, `readme.htm` | install; CD | The readme |
| `SavedGame\` | install | Made empty by setup |
| `RESOURCE\MOVIES.MGF` | CD only | Six Bink movies (26 MB) |
| `RESOURCE\MUSIC.MGF` | CD only | Twelve pieces of music (132 MB) |
| `DIRECTX\` | CD only | DirectX 7.0a's installer, not the game's |
| `AUTOLOAD.EXE`, `EREG.EXE`, `SETUP.EXE` | CD only | The CD's start menu, an electronic registration, and setup |

The `.mgf` files are archives, every one laid out alike; they're to have
a page of their own once a reader for them is written.

### Its program

`Battleship2.exe` is one program built with Visual C++ 6 (its linker
version 6.0, a static C runtime): no DLL of its own but Bink's. Its
imports are KERNEL32, USER32, GDI32, ADVAPI32 (the registry), ole32
(`CoCreateInstance`), DDRAW (`DirectDrawCreate`,
`DirectDrawEnumerateExA`), DSOUND (`DirectSoundCreate`, by ordinal) and
`binkw32.dll` (13 functions, from `_BinkOpen@8` to `_BinkCopyToBuffer@28`).
The interfaces it asks for, by the GUIDs in its data, are DirectX 6's:
`IDirectDraw4`, `IDirect3D3` and `IDirect3DTexture2`, and DirectPlay's
`IDirectPlay4A` and `IDirectPlayLobby3A`, with the TCP/IP and IPX
service providers. Its strings name a software renderer of its own beside
Direct3D's (`ClassicSW.geo`, `ClassicHW.geo`).

It finds the CD by looking for `Resource\Movies.Mgf` on each drive's root
(`%c:\Resource\Movies.Mgf`, with `GetDriveTypeA` imported), and says it
can't be run from a network drive *(from the code)*: read from its strings, not traced.
`-novideo` on its command line skips the intro, as its readme says:
the first argument, matched whole (0x4391e7).

### What it writes, and the registry

- It writes its officers' files (`<name>.buc`) and `DisplaySettings.ini`
  beside the program, in the game's folder, as seen in its runs. It
  makes no folder: `CreateDirectoryA` isn't among its imports, nor any
  other way to make one.
- Neither `SavedGame\` (setup's) nor `SavedGames\` (its own strings')
  is used: 1.0 neither saves nor loads a game. `SavedGames\*.sav` is
  listed (0x425800, through `_findfirst` at 0x414ec0) only where the
  pause menu (0x416b10) gives 6 (0x4383f7), and it gives only 3, 4 or 5
  (0x416d2b, 0x416ce9, 0x416cf0). The name picked there goes to
  0x44e9a0, which only returns, and which is also given the error codes
  of failed DirectDraw and Direct3D calls: a log left empty in the
  release *(inferred)*.
- The only registry key it opens is
  `HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\CentralProcessor\0`,
  for its `~MHz`, else `~Mhz`, else `~mhz` (0x450c50): the processor's
  speed, kept at 0xb377a4. Setup's key is never read. Without the value
  it times the processor's time stamp counter (`rdtsc`) against
  `QueryPerformanceCounter`, its thread at priority 15 (0x450ef0).
- The speed picks the movies' size (0x412080): below 285 MHz
  `<name>LD.bik`, the screen set to 320×240 while it plays; else
  `<name>HD.bik` at 640×480. Both sizes of `Intro` and `MGILogo` are in
  `MOVIES.MGF`.

### Telling the release apart

The one release known, English 1.0, is told by `Battleship2.exe` and
`Data.mgf`, their sizes and the MD5s of their first 5,000 bytes. Any
other is taken by those two files' names as an unknown release.

## In Reluva

- **Detection** (`detectGame`): the release by `kVariants`, else by its
  files' names.
- **Import** (*Import Game...*): from the CD (or a copy of it), the
  cabinet's files are taken out to the top of the game's folder and the
  CD's two `RESOURCE` archives copied to its `Resource\` folder, so the
  game runs with no CD; 214 MB in all. From an install, its files are
  copied as they are, and *Add CD or installed game...* adds the CD's
  archives. An install and a copy of the CD side by side in one folder
  are found together, the install's files taken over the cabinet's.
  `SavedGame\` isn't made: an import copies only files, and the game
  doesn't use it.
- **The processor's speed:** the registry has setup's values but no
  `~MHz`, and Reluva's time stamp counter runs at 1 GHz by the
  process's clock, so the game finds 1000 MHz and plays the HD movies:
  `IntroHD.bik` is the one asked for in the run command's `-lookups`.
- `reluva-tool import <CD or install> <dest>` does the same.

## Sources and checks

- **Where the facts come from:** the English 1.0 CD's files and an
  install made from it; `Battleship2.exe`'s headers, import table,
  strings and GUIDs, read with a PE reader; the readme; its code, read
  disassembled, at the addresses given.
- **How it was checked:** an import from the CD gives all 15 installed
  files byte for byte (their MD5s compared) and the CD's two archives;
  the unit tests (`surfacethunder.unit.detection`) import a made-up CD
  and install. The files it writes and the movie it asks for were seen
  in the run command's runs (`-save`, `-lookups`), and the speed it
  found, 1000, read from 0xb377a4 with `-dump`.

## Open questions

None open.

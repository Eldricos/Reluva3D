# James Bond 007: Nightfire: the game's files

> **Status:** partial · **Code:** `src/engines/nightfire/nightfire.cpp`, `src/engines/nightfire/import.cpp` · **Checked against:** a retail 1.0 install, an image of each disc, and the game's plain modules · **Confidence:** the files confirmed; what they do and what the game writes from the code unless marked

## Overview

What the installed game and its two CDs hold, which of those files
Reluva needs, leaves alone or copies, and where the game writes once it
runs: its saves and settings outside the install, its logs inside it.

## How it works

### The install

The setup (Wise) copies the game into one folder. A retail 1.0 install
holds 125 files, 1,198,112,925 bytes:

| Group | Files | Bytes |
|---|---:|---:|
| The program's modules, the game's two DLLs, `Bond.exe`, `gamespy.ico` | 20 | 7,465,919 |
| SafeDisc's files | 4 | 1,111,392 |
| The installer's uninstaller and log | 2 | 167,862 |
| `EA Support/` | 8 | 2,282,097 |
| `bond/assets.007` | 1 | 484,612,793 |
| The front-end movies (the logos and the intro) | 6 | 38,356,494 |
| The mission movies, also on CD 2 | 35 | 629,323,508 |
| The music | 49 | 34,792,860 |

| File | What |
|---|---|
| `Bond.exe` | The launcher, wrapped by SafeDisc 2: its section table has SafeDisc's `stxt774` and `stxt371`, so its code is taken to be encrypted *(inferred)*. It makes the window, starts the renderer, the menus and the engine, and runs the frame loop *(inferred)* |
| `engine.dll` | The engine. Its only export, `Sys_EngineAPI`, hands its caller a table of the engine's entries. Its version resource names Gearbox Software, "Gearbox Software hw", 1.0.0.1 |
| `RenderD3D.dll` | The renderer, on Direct3D 8 |
| `GUI.dll` | The menus: it reads the menu scripts through the engine's files |
| `Audio.dll`, `AudioFilterOgg.dll`, `AudioFilterWav.dll` | Sound on DirectSound 8, and its Ogg Vorbis and WAV decoders |
| `Platform.dll`, `Containers.dll`, `Streams.dll` | Gearbox's runtime: memory, files, threads, lists and streams; `Streams.dll` reads the archive |
| `zlib.dll`, `ogg.dll`, `vorbis.dll`, `vorbisfile.dll` | Third-party libraries, as their names say |
| `msvcrt.dll` | Microsoft's C runtime, 6.00.8797.0, which `vorbis.dll` and `vorbisfile.dll` import *(confirmed)* |
| `d3dx8d.dll`, `GbxRuntime.dll` | Not loaded: no module imports them or names them, `Bond.exe`'s readable strings included *(inferred)* |
| `gamespy.ico` | An icon |
| `Secdrv.sys`, `DrvMgt.dll`, `00000000.016`, `00000000.256` | SafeDisc's driver, its DLL and its two data files |
| `UNWISE.EXE`, `INSTALL.LOG` | The setup's uninstaller and its log, which names the account that installed the game |
| `EA Support/` | EA's registration, system information and uninstall programs, EA's own help file, DirectX's licence, and the game's readme, `readme.txt` |
| `bond/dlls/game.dll` | The game's server side: its rules, weapons, gadgets, AI and missions |
| `bond/cl_dlls/client.dll` | The game's client side: its screen display, input, prediction and effects |
| `bond/assets.007` | The game's archive ([formats/assets.md](../formats/assets.md)): 8,395 files, its maps, models, textures, sounds, menu scripts, fonts and configs among them |
| `bond/movies/*.avi` | 41 movies, Intel Indeo 5: the 6 front-end ones, and the 35 mission ones (m1 has 6, m2 4, m3 5, m4 6, m5 2, m6 to m9 3 each) |
| `bond/sound/music/mission/` | 49 Ogg Vorbis tracks, in a folder for each mission's setting and one for the menus |

- **Loose files in `bond/` win over the archive:** engine.dll's file
  opener tries its search paths first, and the archive only when none
  of them has the file (0x43040a15–0x43040ab7). The archive's own
  `movies` folder is empty, and it holds no music. Reluva finds them
  the same way ([formats/assets.md](../formats/assets.md#in-reluva)).
- **A player's own files** can live in `bond/` too: the readme's
  dedicated server guide keeps a server's settings and map list there.
- **The readme** says the release is version 1.0. engine.dll says so too:
  it reports 1.0.0.0 unless a `sierra.inf` beside it names another patch
  version (0x43057ea0), and a retail 1.0 install has none.

The files the release is recognised by ([In Reluva](#in-reluva)):

| File | Size | MD5 of the first 5,000 bytes |
|---|---:|---|
| `engine.dll` | 1,273,856 | `3a4b749e458ab7be25e2229c323cfe2e` |
| `bond/dlls/game.dll` | 1,560,576 | `37935962d917807a817bf4b92e231b8c` |
| `bond/cl_dlls/client.dll` | 708,608 | `48ac138394fdf7fb26b135cc2924605e` |
| `bond/assets.007` | 484,612,793 | `dcde817196271f1afeb8f282e3eec64e` |

### CD 2

Disc 2's image is a plain data CD: one Mode 1 track of 307,496 sectors
of 2,048 bytes, with ISO 9660 and Joliet file systems. Its `.mds`
descriptor has no subchannel or physical-mark data, so its `.mdf` is, in
effect, an `.iso`. The primary file system's names are cut to 8.3
(`NIGHTF~1`); only Joliet's are the real ones.

| File | Size | What |
|---|---:|---|
| `Nightfire/bond/movies/*.avi` | 629,323,508 | The 35 mission movies, byte for byte the installed copies, in the install's own layout below a `Nightfire` folder |
| `00000001.TMP`, `00000002.TMP` | 2,048 and 317,440 | SafeDisc's |
| `autorun.inf`, `bond.ico` | 101 and 3,262 | The disc's autorun entry and its icon |

An install may leave the mission movies on CD 2: the readme's minimum
disc space, 675 MB, is too little for them beside the rest of the game
*(inferred)*. `Bond.exe`'s readable data names the movies below the
install, a CD drive's path to them, and a prompt for CD 2, so it looks
for them in the install, then on CD 2, and asks for the disc when
they're in neither *(inferred)*.

### CD 1

An image of disc 1 is a plain data CD like disc 2's: one Mode 1 track
of 2,048-byte sectors, with ISO 9660 and Joliet file systems. That the
folders the import reads (`Nightfire/`, `Support/EA Support/`) and
`setup.exe` beside them are the pressed disc's is inferred, as their
files match a retail 1.0 install's
([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)). It holds all of the game
but the mission movies, loose, in the install's own layout below a
`Nightfire` folder, beside the setup and the programs it offers:

| Folder | Files | Bytes | What |
|---|---:|---:|---|
| `Nightfire/` | 75 | 564,342,790 | The game: the program's modules and the game's two DLLs, `gamespy.ico`, `bond/assets.007`, the 6 front-end movies and the 49 music tracks |
| `Support/` | 20 | 35,094,232 | GameSpy Arcade's installer and a Microsoft redistributable, by their names, and an icon; DirectX 8.1b's setup (9 files); and `EA Support/` (8 files) |
| The top | 6 | 27,384,630 | `setup.exe`, the Wise setup, and its `wisemutx.dll`; SafeDisc's `00000001.TMP` and `00000002.TMP`; `autorun.inf` and `bond.ico` |

- **`Nightfire/` is the install's:** each of its 75 files is byte for
  byte the file at the same path in a retail 1.0 install *(confirmed)*.
  So the release is told from them as from an install.
- **`Support/EA Support/`** is the install's `EA Support/`, its 8 files
  byte for byte, the readme among them *(confirmed)*.
- **What the install has that `Nightfire/` lacks:** `Bond.exe` and
  SafeDisc's four files, which the setup installs *(inferred)*; the
  uninstaller and its log, which the setup writes; `EA Support/`, from
  `Support/`; and the 35 mission movies, which are on CD 2.
- **The two CDs together** hold everything Reluva needs, without the
  setup: CD 1's `Nightfire/` and readme, and CD 2's movies.

### Where the game writes

**Its own folder.** engine.dll asks Windows for the user's local
application data folder (`SHGetFolderPathA`, with the flag that makes
it), adds `Gearbox Software\Nightfire\` and the game folder's name,
makes the folders, and adds the result to its search paths
(0x43040ee0–0x430410c5). It keeps the path at 0x43481c28, which
0x430410d0 returns. The game folder is `bond` *(inferred)*. On
Windows XP that's
`C:\Documents and Settings\<user>\Local Settings\Application Data\Gearbox Software\Nightfire\bond\`,
and on later Windows `%LOCALAPPDATA%\Gearbox Software\Nightfire\bond\`
*(inferred)*. Into it go:

- **`config.cfg`,** the settings and key bindings, written by the
  engine's entry for it (0x430707a0, into 0x43057240) and by nothing
  else. The launcher calls it on the way out *(inferred)*.
- **The saves,** `.sav` files in its `SAVE\` (0x4305a900), each starting
  with `JSAV` (the reader, 0x4305b0ce).
- **The menus' settings,** as `SAVE\<name>.gui` (0x430a5089).
- **Screenshots,** as `Snapshot<number>.png`, the first number not yet
  used (0x43052360).

So an install folder holds no saves, and copying one brings none.

**The install's game folder,** `bond/`, which the engine joins from its
base folder and the game folder's name (0x43040f59–0x43040f9b):

- **`qconsole.log`,** the console's text, when the engine was started
  with `-condebug` (0x430434b4, 0x430438fa).
- **`logs/L<month><day><number>.log`** (0x43082960), a server's logs
  *(inferred)*.
- **`banned.cfg` and `listip.cfg`** (0x43088600, 0x43088a40), a
  server's bans *(inferred)*.
- **`status.log`,** added to (0x430598ec).
- **`maps/graphs/<map>.nod`,** a map's AI node graph, which game.dll
  writes when it builds one (game.dll 0x42087aaa); when it does
  hasn't been followed.

**The current folder,** which the launcher sets to the install
*(inferred)*:

- **`MemHunkReport.txt`** (0x43099a20) and
  **`RuntimeMemoryReport_<number>.txt`** (0x430591c2), the engine's memory
  reports, the first added to and the second under the first number not
  yet used.
- **`hwinfo.txt`,** which RenderD3D.dll adds to (RenderD3D.dll
  0x44001410); what calls it hasn't been followed.

**Elsewhere:** `c:\hllog.txt`, which engine.dll's logging routine adds
to when it's given no other file (0x43041780); `status.log` is written
through the same routine.

**The registry:**

- **`HKCU\Software\Gearbox Software\Nightfire`:** the engine's video
  menu writes the display settings there, `DisplayWidth`,
  `DisplayHeight`, `DisplayDepth`, `DisplayRefreshRate`,
  `DisplayMultisampleCount` and `DisplayVSYNC` (0x430a1a51–0x430a1b1c),
  and no plain module reads them. `Bond.exe`'s readable data names them,
  so the launcher reads them before it opens the display *(inferred)*.
- **`HKLM\SOFTWARE\GEARBOX\NIGHTFIRE`:** the engine reads its `region`,
  tests it for `EN` (0x4309ffe0), and keeps the answer (0x430a0070);
  where the answer is used hasn't been followed.

## In Reluva

### Recognising it

- **The English 1.0 release** is recognised by the four files in
  [The install](#the-install)'s last table, each by its size and the MD5
  of its first 5,000 bytes, in `kVariants`
  (`src/engines/nightfire/nightfire.cpp`). The library then shows it as
  version 1.0, in English.
- **Any other release** (1.1, another language, an English release
  with other files, an install changed by a community patch) is found
  by those four files' names alone, as "James Bond 007: Nightfire (unknown release)",
  with no version or language.
- **`Bond.exe` is no key:** SafeDisc wraps it, so Reluva takes no
  signature of it, and an official patch's launcher may differ from
  1.0's. A folder without it is still
  found; one without any of the four isn't. It isn't hashed, whole or in
  part: a signature's first 5,000 bytes would reach past its headers into
  its encrypted `.text`, which starts at file offset 0x1000
  ([PLAN.md](../PLAN.md#decisions)).
- **Not found:** the game a folder further down (so not CD 1's top,
  though its `Nightfire/` is found, as an install without `Bond.exe`
  is), `bond/`'s files laid out at the top, and CD 2 or a copy of it.
  Names match in any letter case, folders' too.
- **Its icon** is `Bond.exe`'s, from its resource section, which
  SafeDisc leaves plain; engine.dll's serves a copy without `Bond.exe`.
  Reluva's icon reader (`decodeGameIcon`, `src/gui/game_icon.cpp`) loads
  the file and parses only its headers, its section table and its
  resource tree, and decodes the icon that tree points to. In `Bond.exe`
  the tree and the three resources it names (the icon, its group and a
  dialog) all lie in `.rsrc`, at file offsets 0x1a000–0x1b000.

### Importing it

*Import Game...* (and `reluva-tool import`) copies the game into a folder
of its own:

- **Where it looks:** the folder chosen (or a file's folder), the
  folders directly in it, then the `.iso` and cue-sheet images in any of
  them, for a part no folder gave. So the install or CD 1, and CD 2, can
  sit side by side. A path that isn't there gives nothing, even beside
  the install or inside it.
- **The install** is a folder Reluva recognises. It's copied whole
  except SafeDisc's four files, `UNWISE.EXE`, `INSTALL.LOG`, and
  everything in `EA Support/` but its `readme.txt`, which stays at the
  same path. The unused DLLs and `msvcrt.dll` are copied too. A second
  install, or CD 1 beside it, adds only the files the first lacks, and
  the release is the first's.
- **CD 1:**
  - **Found** as a folder whose `Nightfire/` Reluva recognises as the
    game, with `setup.exe` or `Support/EA Support/readme.txt` beside it,
    which tells it from the folder an install named `Nightfire` is in;
    or as an image whose `Nightfire/` holds the game, read by its Joliet
    names. Its `Nightfire/` chosen on its own is taken as an install,
    without the readme.
  - **Taken:** only the game's folder and the readme. Everything below
    `Nightfire/`, at the same path (an image's files by their sectors),
    and `Support/EA Support/readme.txt` as `EA Support/readme.txt`, where
    Manual and Documents finds it.
  - **Left:** everything else a copy of the disc may hold: the setup and
    its DLL, the rest of `Support/`, the autorun and SafeDisc files, and
    any other folder.
  - **The release** is detection's, on a copy of the files and on an
    image alike, whose files' first 5,000 bytes are read off it. With no
    `Bond.exe`, the library's icon is `engine.dll`'s.
- **CD 2,** as a copy of its files or as an image read by its Joliet
  names, gives each mission movie the plan lacks, into `bond/movies/`
  spelled as the install spells it. Its SafeDisc, autorun and icon files
  are left. Neither CD 1 nor the folder an install named `Nightfire`
  sits in is taken for CD 2: their `Nightfire/bond/` has the archive
  beside the movies. The folder chosen may be one inside a copy of CD 2,
  its `Nightfire`, `Nightfire/bond` or `Nightfire/bond/movies` (in any
  letter case): the copy it's in is then checked as CD 2 by the same
  rule, so an install named `Nightfire`, or its `bond/`, still isn't.
- **Without the install or CD 1** the plan is incomplete, and says to
  add one; it says it holds CD 2's mission movies only when it holds
  some. When the install or CD 1 is found but nothing of its `bond/`
  could be read (`engine.dll` is in the plan, the archive isn't), the
  plan says the game's `bond` folder couldn't be read, rather than
  asking for the game again, and is incomplete. A plan without all the
  mission movies says how many are missing, and that they're on CD 2.
  *Add CD 1 or Installed Game...*, or *Add CD 2...*, adds the part the
  plan lacks, and a complete plan offers neither; anything that is none
  of the three is refused, and so is a part already in the plan.
- **An `.mds` and `.mdf` pair,** of either CD, isn't taken, from its
  folder or as the file: Reluva reads `.iso` and cue-sheet images only
  ([cd-images.md](../../../common/cd-images.md)).
- **Saves** aren't brought, as the install holds none.

### In the launcher

- **Missing Content,** under Installation in the details panel, says how
  many of the 35 mission movies aren't in `bond/movies/` (by name, in
  any case), that they're on CD 2, and how to add them. The game is
  added without them: they're cut scenes, and whether it plays on without
  them isn't known ([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)).
- **Manual and Documents** offers `EA Support/readme.txt` as Readme, in
  an added install and an imported one alike.
- **Verify Game Files** checks the four files the release is recognised
  by. A missing one is named. One that isn't 1.0's makes the copy count
  as an unknown release, whose files are checked by name alone, so it
  isn't named as damaged. Then it opens `bond/assets.007` and reads and
  inflates every file in it, in any release, as its layout is the
  engine's: a damaged directory, or a file that doesn't unpack to its
  size with a sound Adler-32, is named
  ([formats/assets.md](../formats/assets.md#in-reluva)).

### What it writes

Hosted, the game has the install as drive C, and everything it writes,
in the install or elsewhere, goes under a save folder, at the same path,
and is read back from there first; the install isn't changed. Its own
folder is then the save folder's `WINDOWS/Application Data/Gearbox
Software/Nightfire/bond/`, the emulator's local application data, and
the registry is seeded from Reluva's settings each run
([hosting.md](hosting.md#in-reluva)). So far the engine stops before it
writes a file: it only makes its own folder. Run doesn't host the game
yet, so from the launcher nothing is written.

## Sources and checks

- **Where the facts come from:**
  - listings, sizes and hashes of a retail 1.0 install's files and of
    an image of each disc, and a walk of every entry of the install's
    archive;
  - the readme, `EA Support/readme.txt`;
  - engine.dll's, game.dll's and RenderD3D.dll's code, at the addresses
    given (at the modules' preferred bases), and every module's import
    table and version resource;
  - of `Bond.exe`, its headers, import table, resource section and the
    readable strings of its unencrypted `.rdata` only, with its size but
    no hash.
- **How it was checked:**
  - `reluva --hash` gives the table's hashes, and `reluva --detect`
    recognises the install as the 1.0 release, opening only its four
    files;
  - disc 2's movies, and disc 1's `Nightfire/` and `EA Support/`, were
    compared byte for byte with the install's;
  - `reluva-tool import` planned the install alone, a copy without its
    mission movies, and that copy with disc 2's files and with its image
    read as an `.iso`, whose 35 movies came out byte for byte; then a
    copy of disc 1's files, and its image read as an `.iso`, alone and
    with disc 2's files or image: the 75 files of its `Nightfire/` and
    the readme, as the 1.0 release, and with disc 2 its 35 movies; then
    disc 2's files chosen from inside, as their `Nightfire/`,
    `Nightfire/bond/` and `Nightfire/bond/movies/`, alone and added to
    disc 1's copy; and a path that isn't there, beside the install and
    inside it, which found nothing;
  - `nightfire.unit.detection`, `nightfire.unit.import` and
    `nightfire.engine` test the rules in [In Reluva](#in-reluva) on
    made-up files ([TESTING.md](../TESTING.md)).

## Open questions

- What the HKLM `region` changes, and whether this release is the US or
  the European English one ([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)).
- Whether the game plays on without the mission movies, or stops to ask
  for CD 2.
- When game.dll rebuilds a node graph, and what makes RenderD3D.dll
  write `hwinfo.txt`.

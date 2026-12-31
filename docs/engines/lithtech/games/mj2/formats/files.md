# Mysterious Journey II: what is where on the CDs and in an install

> **Status:** partial · **Code:** `src/engines/lithtech/detection.cpp` · **Checked on:** English 1.01, three CDs and an install of it · **Confidence:** confirmed unless marked

## Overview

The three CDs hold an installer and one set of cabinets with the whole
game. Installed, the game is a folder of programs and six archives, and
needs no CD: no check for one, copy protection or packed program was seen
in it *(from the code)*.

## Layout

### The CDs

Each has one data track. All sectors' checksums (EDC) match.

| CD | Files | What |
|---|---|---|
| 1 | `Setup.exe`, 298,455 bytes; `Data.gip`, 629,145,600 bytes | the installer (Ghost Installer), and the first cabinet |
| 2 | `Data.001`, 629,145,600 bytes | the second |
| 3 | `Data.002`, 311,266,229 bytes | the third |

The cabinets hold 25 of the installed files, and `db.pdb`, the
installer's own data *(inferred)*: [cabinets.md](cabinets.md).

### An install

| File | Bytes | What |
|---|---|---|
| `MJ2.exe` | 36,864 | starts the game |
| `Lithtech.exe` | 1,892,352 | the engine |
| `SndDrv.dll` | 65,536 | the engine's sound |
| `server.dll` | 1,609,816 | a debug build of the engine's server, unused *(inferred)* |
| `ltmsg.dll` | 24,576 | the engine's messages *(inferred)*; `Lithtech.exe` loads it |
| `ogg.dll`, `vorbis.dll`, `vorbisenc.dll`, `vorbisfile.dll` | | Ogg Vorbis, by Xiph |
| `l3codeca.acm` | 290,816 | Fraunhofer's MP3 decoder; `SndDrv.dll` loads it, but no MP3 was found |
| `msvcrt.dll`, `msvcp60.dll`, `msvcirt.dll` | | Microsoft's C and C++ libraries |
| `MSVCRTD.DLL`, `MSVCIRTD.DLL`, `MFC42D.DLL` | | their debug builds |
| `Engine.REZ` | 102,162 | [archive](rez.md): the engine's own files |
| `Game2.rez` | 42,784 | archive: effects |
| `Game.rez` | 896,853,540 | archive: the game's code, textures, models |
| `Worlds.rez` | 1,275,241,904 | archive: the worlds |
| `Sounds.rez` | 343,219,285 | archive: sounds and music |
| `Lang.rez` | 358,275,275 | archive: voices and text |
| `autoexec.cfg` | 8,750 | the engine's settings: 1024 by 768 in 32 bits, details, effects |
| `Profiles/Default.prf` | 1,328 | the player's settings and keys |
| `Save/ScreenSave.dtx` | 16,548 | a picture for a saved game *(inferred)* |
| `ReadMe.txt`, `AdventureCompany.url`, `INSTALL.LOG`, `Uninstall.exe` | | not in the cabinets |

### The programs

- **`MJ2.exe`** only runs
  `lithtech.exe -rez engine.rez -rez Save -rez Game2.rez -rez Game.rez -rez
  Worlds.rez -rez Sounds.rez -rez Lang.rez -windowtitle "Mysterious
  Journey II"`.
- **`Lithtech.exe`,** linked on 30 October 2003, is LithTech Jupiter, as
  the credits name it: client, server and renderer in one, for Direct3D 8,
  DirectInput 8 and Windows sockets. It can play Bink movies through
  `Binkw32.dll`, which isn't there, nor is any movie.
- **MMX, SSE and 3DNow!** are used only where CPUID says they are there
  (0x4bf000 to 0x4ca000), but for a few MMX instructions near 0x57c400
  *(from the code)*.

The game's own code is in `Game.rez`. The engine writes these out as
temporary files and loads them:

| File | Bytes | What |
|---|---|---|
| `CSHELL.DLL` | 1,527,808 | the player's side: screens, controls, camera |
| `OBJECT.LTO` | 2,953,216 | the worlds' side: some 510 classes of object, 23 of them puzzles, `Puzzle_P01` to `Puzzle_P33` |
| `CRES.DLL`, `SRES.DLL` | 94,208; 31,744 | their resources |

They reach the engine by interfaces asked for by name, such as
`ILTClient.Default` and `IServerShell.Default` *(from the code)*. The
puzzles are compiled code: there is no script to interpret.

### What the archives hold

| Archive | Files | What |
|---|---|---|
| `Engine.REZ` | 11 | the console's font, and 10 render styles (`.ltb`) |
| `Game2.rez` | 24 | 3 pixel shaders (`.ps`), render styles, texture scripts (`.tfs`), 4 models |
| `Game.rez` | 2,487 | 1,873 textures (`.dtx`); 275 models and render styles (`.ltb`); 215 `.tfg` and 5 `.tfs`, on how textures move and mix *(inferred)*; 42 `.spr`, 40 texts, 6 vertex shaders, 17 `.pcx`; effects (`CLIENTFX/`, `CLIENTFX.FXD`); the libraries above |
| `Worlds.rez` | 27 | the worlds (`.dat`), 17 to 88 MB each, all version 85 |
| `Sounds.rez` | 270 | 253 sounds (`.wav`: PCM, but one in IMA ADPCM), 17 pieces of music (`.ogg`) |
| `Lang.rez` | 776 | 425 voices (`.wav`, 52 minutes); 348 lip-sync files (`.lip`, which start with `SPIL`); all the game's text (`LOCALE/CRES.TXT`); a font; the loading picture |

`TEXTURESCRIPTS/UVROTATE.TFS` and its `.TXT` are in both `Game2.rez` and
`Game.rez`, byte for byte the same.

### Settings and saves

`Default.prf` is text in sections. Its `[Bindings]` give each action up to
three keys, as `"##17@##4@ "`: DirectInput's key numbers in decimal, here
**W** and **3** *(inferred)*.

The game writes the player's files under `Save/`, a folder for each saved
game ([running.md](../systems/running.md#saved-games)), and a text for
each world in `Worlds/`. They haven't been read.

## In Reluva

`src/engines/lithtech/detection.cpp` recognises the release by the size
and start of `Lithtech.exe`, `Game.rez`, `Lang.rez` and `Worlds.rez`.
`Lang.rez` is among them as another language would change it. Nothing else
is read yet.

## Sources and checks

- **Where the facts come from:** the three CDs' images and an installed
  folder; the programs' imports, strings and code; the credits in
  `CRES.TXT`; what the program loaded and wrote in the
  [trial](../research/hosting-trial.md).
- **How it was checked:** each archive's files counted by a script that
  reads all six to their ends; the sound files' headers all read; the
  cabinets' files compared with the install's.

## Open questions

- Whether anything reads `server.dll`.
- The formats inside the archives. They are read in the plan's phase 6.
- What the saved games hold.

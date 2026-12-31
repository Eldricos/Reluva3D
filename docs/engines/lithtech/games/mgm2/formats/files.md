# Mini Golf Master 2: what is where on the CD and in an install

> **Status:** partial · **Code:** `src/engines/lithtech/detection.cpp` · **Checked on:** the English release, its CD's image and an install of it · **Confidence:** confirmed unless marked

## Overview

One CD, labelled `MGM2`. Its `setup.EXE` holds the whole game, and puts it
in a folder with no need of the CD afterwards. The game reads nearly all
its data from one archive, `MINIGOLF.REZ`.

## Layout

### The CD

| Path | Size | What |
|---|---|---|
| `setup.EXE` | 54,227,081 | The installer, with every file of the game inside |
| `setup.ini`, `AUTORUN.INF`, `egames.ico` | | What the installer is told, and the CD's icon |
| `setups/` | 36,155,540 | DirectX's own installer |
| `IE6/`, `browsersetup.EXE` | 72,445,058 | Internet Explorer's, for the game's web pages *(inferred)* |

The CD's image is 163,350,528 bytes, MD5 `e4438f10065de3acf3450cde80f2ee63`.

### The installer

`setup.EXE` is a Wise installer that's also a zip archive: each file has a
zip header before it, and the archive's directory is at the end. Reluva's
own zip reader opens it as it is
(`src/common/zip.cpp`). The directory names 149 files, in capitals and
without folders, and five names are there twice. Two more files come first
with no name and aren't in the directory: 16,824 and 17,982 bytes, the
second the installer's script *(inferred)*.

An install has 139 files. 136 of them are in the installer, byte for byte.
The other three are written as it installs: `UNWISE.INI`, `INSTALL.LOG`
and `assets/external.txt`. Every file of `Game/`, the game itself, is found
by its name alone.

### An install

| Folder | What |
|---|---|
| `Game/` | The game: 22 files, below |
| `assets/` | Web pages by the publisher: a menu, and the game's instructions (`instructions.htm`, `instructions.txt`) |
| `register/` | A registration program |
| The top | The uninstaller, `UNWISE.EXE` |

The programs in `Game/`, all built with Visual C++ 6, none of them packed
or encrypted:

| File | Size | Built | MD5 | What |
|---|---|---|---|---|
| `MiniGolf.exe` | 3,002,368 | 26 June 2002 | `4fc82b5c84d8ffb2b78a62ae567223c5` | The game's launcher: display options, and starting `client.exe` |
| `client.exe` | 766,006 | 5 June 2002 | `db7d4a28c174b3d0b5a402a21cae04d5` | The engine |
| `cshell.dll` | 897,080 | 25 June 2002 | `5d577c438b4ca2c83b27a3ffd38c4ed1` | The game's client shell: menus, camera, panels, scoring *(inferred)* |
| `object.lto` | 876,600 | 7 June 2002 | `2f13122ea1421094e6459e20fe7615b9` | The game's object library: the worlds' objects *(inferred)* |
| `d3d.ren` | 344,064 | 5 June 2002 | `4fb4796119954945e7e85459bc57b3f3` | The Direct3D renderer |
| `Soft.ren` | 282,694 | 5 June 2002 | `75d50c99778a2a5153091b353ac3b6dd` | The software renderer |
| `server.dll` | 335,872 | 5 June 2002 | `a371ef40e203c6f1ea4a5cc594ffacbe` | A server apart from the client; nothing loads it in play |
| `mss32.dll`, `MP3DEC.ASI` | 347,648 and 126,464 | | | The Miles Sound System and its MP3 decoder |
| `CRes.dll`, `SRes.dll`, `DE_Msg.dll` | 73,728 and 45,056 twice | | | Texts, for the client shell, the object library and the engine |
| `CDAudio.dll`, `ima.dll` | 102,400 and 122,880 | | | Music from a CD, and Interactive Music. The second needs libraries that aren't there |

And the rest:

| File | Size | MD5 | What |
|---|---|---|---|
| `MINIGOLF.REZ` | 106,481,553 | `0950cb70bd665f8d8af6de9f7eec88c4` | All the game's data ([rez.md](rez.md)) |
| `default.cfg` | 3,422 | `6a6a818c73488fd1b256a6c367e93d2b` | Settings and key bindings ([running.md](../systems/running.md#settings-and-saves)) |
| `ReadMe.txt`, `Help.txt` | 16,164 and 8,036 | | How to play, and help with problems |
| `icon.ico`, `egames.ico`, `egames.url` | | | The publisher's icon and link |
| `MP3DEC.AS6` | 141,312 | | Another build of the MP3 decoder; nothing loads it *(inferred)* |

### Inside the archive

`MINIGOLF.REZ` has 1,901 files in 87 folders:

| Kind | Files | Bytes | What |
|---|---|---|---|
| `DTX` | 1,214 | 41,372,024 | Textures: 256 colours with a palette, in 4 sizes *(inferred)* |
| `DAT` | 163 | 43,209,387 | Worlds ([dat.md](dat.md)) |
| `WAV` | 101 | 16,897,698 | Sounds and music: 98 are 16-bit PCM in mono at 22,050 Hz, 3 are MP3 |
| `PCX` | 258 | 2,864,067 | Menus, panels and course signs; all but 2 have 256 colours |
| `ABC` | 59 | 1,861,685 | Models, "MonolithExport Model File v6" |
| `SPR` | 18 | 1,956 | Sprites: a list of textures to show in turn |
| `PCF` | 18 | 23,544 | Fonts, each beside a picture of its letters |
| `DEF` | 18 | 4,931 | Courses, as text: name, sign, music, and the variables its progress is kept in |
| Others | 52 | 86,668 | Leftovers of the editor and of Photoshop, and a few text files |

### Named but not there

- **`Music.rez`:** the game's launcher tells the engine of it. The music is
  in `MINIGOLF.REZ`, so it isn't missed *(inferred)*.
- **Movies:** `cshell.dll` names `movies\ThirdLaw.smk`, an intro and an
  ending. None is on the CD. They look like leftovers *(inferred)*.

### Leftovers

Names from KISS: Psycho Circus are all through the files and the
libraries' strings: `starbearer`, `beastking`, `realm1` to `realm5`. The
engine is that game's version *(inferred)*.

## In Reluva

### Recognising it

By four files: `client.exe`, `cshell.dll` and `object.lto`, each by its
size and the MD5 of its first 5,000 bytes, and `MINIGOLF.REZ` by its size.
`MiniGolf.exe`, the game's launcher, isn't asked for, as Reluva doesn't run
it. The same four names alone give *unknown release*. They're looked for in
the folder chosen, then in its `Game` folder, so an install is found by
either; Scan for Games lists it once.

### Importing it

*Import Game...* takes an install, the CD or a copy of it (its `setup.EXE`
is opened as a zip archive), or the CD's image, `.iso` or `.cue`. The
installer is read inside the image, with nothing unpacked beside it. Each
file's CRC is checked as it's copied.

- **Copied, to the top of the game's own folder:** 18 of the 22 files in
  `Game`, and `instructions.htm`.
- **Left behind:** `egames.url`, `egames.ico`, `MP3DEC.AS6` and
  `server.dll`, which nothing loads in play; the uninstaller, the
  registration program and the publisher's menu.
- **Settings and progress** of an install (`autoexec.cfg`, `game.cfg`,
  `save`) aren't copied.
- **Needed:** the four above, `default.cfg`, `d3d.ren`, `mss32.dll`,
  `MP3DEC.ASI`, `CRes.dll`, `SRes.dll` and `DE_Msg.dll`. A copy without one
  can't be imported, and Import Game names what it lacks.

### Verifying it

When `MINIGOLF.REZ` has the English release's size, each file's size and
whole MD5 are checked, but for `default.cfg` and the texts, which may have
been edited. Otherwise the files needed have to be there, and every folder
of the archive has to read.

## Sources and checks

- **Where the facts come from:** the CD's image, the installed folder, the
  programs' headers and strings, and the calls the programs made as they
  ran.
- **How it was checked:** Reluva's zip reader unpacked `setup.EXE`, with
  every size and CRC right, and each file was compared with the install's.
  An import from the CD's image was compared so too, and the game's own
  program loaded two holes from it in the emulator. The archive's counts
  are of every file in it.

# Star Trek: Starfleet Academy: first survey

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

December 2026, from images of the five CDs and an install made from them.

## The discs

Volume labels `SFACD_1` to `SFACD_5`. Disc 1 has `SETUP`, `DIRECTX`,
`DEMO` (one program, `CSTSOVFD.EXE`, not opened) and `EREG`; every disc has `MOVIES` and `SOUNDS`.
No path is on two discs. Movies and sounds are about 3 GB in all.
`CDLIST.LST` (in `SETUP`, and in `data.dat`) says which disc has which
mission's: `G<nn>` folders are the story between missions, `M<nn>` the
missions, `GRS` some short ones the installer copies.

The installer (`SETUP.INI` and `FILELIST.TXT` in `SETUP\INSTALL.DAT`,
itself an archive of the kind below) only copies files: nothing is packed.

| Installed | On disc 1 | Size | MD5 of the file |
|---|---|---|---|
| `sfa.exe` | `SETUP\SFAVC.___` | 1,928,192 | `1cedb45e3979c577fc7381b36fd3094f` |
| `sfad3d.exe` | `SETUP\SFAD3D.___` | 1,992,704 | `b71ffa4cc17f76740935075e5becdd84` |
| `data.dat` | `SETUP\DATA.DAT` | 42,340,467 | `ad0bb770723d74b0075d3cfb14960231` |
| `music.dat` | `SETUP\MUSIC.DAT` | 41,054,972 | `0e487828aabd33fb07ece71d016d7fd5` |

`sfa.cfg` has two lines, `moviePath=` and `voicePath=`, the CD drive's.

## The programs

Both PE, linked 5 September 1997 (Visual C++, linker 4.20), base
0x400000, with relocations. The main menu says 1.00. `sfa.exe` draws in
software; `sfad3d.exe` through Direct3D execute buffers, and writes
`errlog.txt`. Both import DirectDraw, DirectInput, DirectSound, WINMM's
timer and joysticks, WSOCK32 by ordinal (12 functions), KERNEL32's serial
port functions, USER32 and one of GDI32. No movie or sound library: those
decoders are inside.

The disc check: `0x43d690` takes a disc's number, reads the volume label
of the movies' drive and compares it with `SFACD_%d`. `0x43d920` asks for
the disc ("Insert CD %d") and looks again every 500 ms.

Switches, from the strings at its usage message: `few_stars`, `speech`,
`subtitle`, `texture_off`, `specular`, `difficulty`, `lensflare`,
`callsign`, `serial` among others.

## The archives

`data.dat` (6,195 files), `music.dat` (508) and `INSTALL.DAT` (25) are the
kind published for Fallout 1's `.DAT`: big-endian counts, folder names,
then each folder's files with offset, size and packed size, packed by
LZSS. A scratch reader unpacked all 6,728 to their stated sizes.

| Kind | Files | What it looks like |
|---|---|---|
| `.LWO`, `.LWB` | 2,270 | LightWave objects (`LWOB`), all of them, up to 522 points |
| `.LWS` | 614 | LightWave scenes (`LWSC`), as text |
| `.PCX` | 1,881 | Pictures, 8-bit but for one |
| `.ACM`, `.SCM` | 851 | Sounds. Not Interplay's ACM: see below |
| `.DBE`, `.DBI` | 335 | The library's topics, as text |
| `.INT` | 77 | Compiled scripts: big-endian, starting as published for Fallout's, with the same table of named procedures |
| `.FLC` | 72 | Animations |
| `.SHP`, `.OBJ`, `.DMG`, `.SDF`, `.MDF`, `.KBF`, `.CFG` | about 240 | Ships, objects, damage, screens, pointers, keys and explosions, as text, some with the developers' comments |
| `.SYS` | 71 | Star systems: an IFF `FORM` of kind `SFAS` |
| `.ATK`, `.LRN`, `.SLD` | 163 | Binary: attack patterns, learned tactics, shields, by their names |
| `.SDB` | 32 | Strings (`SDBA`) |
| `.MVE`, `.MRA` | 22 | Movies, and what looks like each one's alpha channel (`MRA0`) |
| `.AAF`, `.FON` | 15 | Fonts; `AAFF` as published for Fallout's |

`SCRIPTS\MISSIONS.TXT` names the missions and their scripts, among them
three marked `(WIP)`.

**Sounds.** (Since found to be Interplay's ACM after all, behind the plain
start: [sounds.md](../formats/sounds.md).) `SFAD`, then a big-endian 1,024, then blocks of that many
bytes. Each block looks like a few plain 16-bit samples followed by packed
data. The tag is checked at `0x401195`; the decoder hasn't been read.

**Movies on the discs.** `Interplay MVE File`, 640 wide at 15 frames a
second. Beside `X.MVE`, `X.SVE` holds the subtitles as text, a frame's
number and a line each. `X.004` and `X.S04` are a movie and its
subtitles too: by their names, alternatives within a scene.

## A trial in the emulator

A scratch host of about 100 lines, on the shared stand-ins as they are,
with no network (WSOCK32 failing to start) and no serial port. It ran each
program with the install as drive C: and disc 1 as D:.

- **Imports:** the shared stand-ins lack WSOCK32 and KERNEL32's 13 serial
  port functions; everything else is there. `nfs` has its own of both.
  Neither program called a serial one in the runs made.
- **Both programs** play the opening movies at 15 frames a second, show
  the menu, and take the keyboard and mouse. The mouse is DirectInput's
  movement, from the middle of the screen.
- **New Game** (`sfa.exe`) plays the first scene.
- **Create Mission** (both), a Bird of Prey against a Gorn light cruiser,
  starts: the bridge, its animated crew, the radar, the enemy on the
  viewscreen in 3D, the music's parts one after another. It ran for 25
  seconds without a fault. Nothing was flown or fired.
- **Speed,** on four processors: `sfa.exe` shows about 1,400 frames a
  second in the battle, `sfad3d.exe` 100. Neither waits between frames.
- **Wrong:** `sfad3d.exe` draws the enemy lit but without its textures,
  which `sfa.exe` shows. `errlog.txt` says it chose the 565 texture format
  and loaded its textures. (Since found, and put right: [PLAN.md](../PLAN.md#phases).)
- **Not tried:** sound (nothing listened to), a campaign mission, saving
  and loading, a change of disc, joysticks, the network.

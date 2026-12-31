# Galaxy Angel: what is where on the CDs and in an install

> **Status:** decoded · **Code:** none yet · **Checked on:** version 1.00, images of its four CDs · **Confidence:** confirmed unless marked

## Overview

The game comes on four CDs and is installed whole: the program reads
nothing from a CD as it runs. Its files are in the installer's cabinets,
but for the voices, which are on CD 2 as they are.

## Layout

### The CDs

Each is one ISO 9660 volume with no Joliet names, made on 22 or 23 July
2002.

| CD | Label | Image, bytes | Holds |
|---|---|---|---|
| 1 | `GA_DISC1` | 428,316,672 | `Setup.exe` and its files, `data1.hdr`, `data1.cab`, `data2.cab`; `GA_start.exe`; `DirectX/`, DirectX 8.1's installers |
| 2 | `GA_DISC2` | 645,191,680 | `data3.cab`, 512 bytes long, and the voices, `gadat011.pak` and `.p00` to `.p04` |
| 3 | `GA_DISC3` | 682,027,008 | `data4.cab` |
| 4 | `GA_DISC4` | 544,436,224 | `data5.cab` |

One name on CD 1 isn't ASCII: a text file in `DirectX/`, its name in
Shift-JIS, which ISO 9660 doesn't allow for.

### The installer

InstallShield 6 (the header's version is 0x0100600c). Its header and
cabinets are laid out as [version 7's](../../../../../common/installshield.md),
the one Reluva reads.

The groups that are the game's, by their first and last entry in
`data1.hdr`:

| Group | Entries | Files | Bytes installed | Where the data is |
|---|---|---|---|---|
| The programs, and all but the movies and voices | 21-54 | 34 | 472,661,884 | `data2.cab`, CD 1 |
| Voices | 60-65 | 6 | 645,141,968 | loose, CD 2 |
| Movies, normal | 66-94 | 29 | 335,300,724 | `data4.cab`, CD 3 |
| Movies, high quality | 95-123 | 29 | 957,669,492 | 13 in `data4.cab`, one of them running on into `data5.cab`; 16 in `data5.cab`, CD 4 |

The two sets of movies have the same names. Setup asks which to install,
and either goes into `Dat\` *(inferred)*.

### An install

| Path | What |
|---|---|
| `GA.exe` | the game |
| `IksBase.dll`, `IksApp.dll`, `Iks2DGrp.dll`, `Iks3DGrp.dll`, `IksSnd.dll` | the engine's libraries ([running.md](../systems/running.md#the-programs-parts)) |
| `EnvCheck.exe`, `Environment.txt` | writes a report on the PC, and that report |
| `GA_Clean.exe` | tidies up when the game is removed *(inferred)* |
| `GA_config.ini` | settings with no screen of their own: the size of the picture (640 x 480), refresh rate (60), multisampling, transform and lighting by the hardware, the sound's rate (44,100) and the most sounds at once (16) |
| `Dat\gadat000` to `gadat042` | the [archives](archives.md) |
| `Dat\gadat100` to `gadat132` | the [movies](movies.md) |
| `save\ga00.sav`... | saved games, made by the game: `save\ga%02d.sav`, as `ga_base.tbl` has it. Each is written as `.tmp` first, then renamed (0x41af80 in `GA.exe`) |

`GA_start.exe`, on CD 1, is what the CD's autorun starts. It finds the
installed game by `Path` in `Software\BROCCOLI\GalaxyAngel` in the
registry, which `GA.exe` doesn't read *(from the code)*.

## In Reluva

Not read yet. An import has to take the cabinets apart itself, as players
report on a download site that Setup fails on a PC that isn't set to
Japanese *(published)*.

## Sources and checks

- **Where the facts come from:** the images, whose MD5s are
  5c2d099c2dd241bca4c657bc5c64015f, 00dc0c5638d7806963c3fa605cf0892c,
  442ed11360afeef748514329780eaf5a and 2ee4ad07ae0826a13a844f3f3b5af23c;
  the installer's header; the programs' text.
- **How it was checked:** a script took out all 92 files of the three
  groups in the cabinets. They and the six loose voice files each match the
  MD5 the header has for them.

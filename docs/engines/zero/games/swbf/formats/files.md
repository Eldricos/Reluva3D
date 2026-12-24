# Star Wars Battlefront: the CDs and the install

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, three CD images and an installed folder · **Confidence:** confirmed unless marked

## Overview

The game comes on three CDs, and is installed whole: 193 files, 2.9 GB.
The install has the program and its data in `GameData/`, the launcher
(`LaunchBF.exe`), and its pictures, texts and tools in `Install/`.

## Layout

### The CDs

| CD | Label | What |
|---|---|---|
| 1 | `BF_1` | `GameData/`: `data1.hdr`, `data1.cab`, `data2.cab`, the setup; `GameData/GameData/Battlefront.exe`; the launcher; DirectX 9.0c |
| 2 | `BF_2` | `GameData/data3.cab` |
| 3 | `BF_3` | `GameData/data4.cab`, `data5.cab` |

The [cabinets](../../../../../common/installshield.md) are InstallShield
7's. Their header names 223 files, 190 of which are in the install at the
same size; the rest are the setup's own and GameSpy Arcade's installer.
`Battlefront.exe` isn't in them: disc 1's is byte for byte the installed
one.

### The game's data

In `GameData/Data/_LVL_PC/`. All but `device.def` are
[`ucfb` files](ucfb.md).

| Where | What |
|---|---|
| `core.lvl` | Fonts, text, shaders |
| `Common/ENG/common.lvl` | What every battle needs: scripts, pictures, effects, classes |
| `Shell/ENG/shell.lvl` | The menus: scripts, pictures, models |
| `mission.lvl` | A nested level for each of 44 missions, each with its script |
| `BES`, `END`, `GEO`, `HOT`, `KAM`, `KAS`, `NAB`, `RHN`, `TAT`, `YAV` | 21 maps' files |
| `SIDE/` | Ten files of units, vehicles and weapons |
| `FPM/` | First-person models, by side; some are empty, 8 bytes |
| `Load/` | Loading screens |
| `Sound/` | [Sounds](sounds.md) |
| `Movies/shell.mvs` | [Films](movies.md) |
| `device.def` | Text: video cards by vendor and device number, and settings for each |

Two of the `_h` maps are byte for byte another map: `TAT/tat1h.lvl` is
`tat1.lvl`, and `YAV/yav2_h.lvl` is `yav2.lvl`. The other three
(`kas2_h`, `nab1_h`, `nab2_h`) hold different chunks from theirs.

## In Reluva

Nothing reads the install yet, but `reluva-tool zero files`, which lists
any folder's.

## Sources and checks

- **Where the facts come from:** the CD images' and the install's own
  files.
- **How it was checked:** the cabinets' files by name and size only; none
  has been unpacked and compared yet. `Battlefront.exe` and the maps alike
  by their SHA-256.

## Open questions

- What the program writes, and where: `GameData/SaveGames/` is empty in
  the install looked at.

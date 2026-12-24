# Star Wars Battlefront: the CDs and the install

> **Status:** partial · **Code:** `swbf/detection.cpp`, `swbf/files.cpp` · **Checked on:** English 1.0, three CD images and an installed folder · **Confidence:** confirmed unless marked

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
7's. The install is two of their file groups, with six files that lie
loose on disc 1:

| From | Files | What |
|---|---|---|
| The group `Launcher Files` | 42 | `LaunchBF.exe` and most of `Install/` |
| The group `Game Files` | 145 | The data, `binkw32.dll`, `eax.dll`, `unicows.dll` |
| Disc 1's `GameData/GameData/Battlefront.exe` | 1 | The program, installed in `GameData/` |
| Disc 1's `Install/docs/english/` | 5 | The readme, the troubleshooting guide, the licence |

The other groups are the setup's own files.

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

- **Recognised** by the program and `mission.lvl`. A copy without every
  data file isn't added.
- **Imported** from an install, or from the CDs or their images as the
  table above says (`planImport`).
- **Verified** by `swbf/files.cpp`: the 142 data files' names, sizes and
  MD5s, from the install. Another release's files are instead read to the
  end of their chunks, but for the films, whose size alone is checked.

## Sources and checks

- **Where the facts come from:** the CD images' and the install's own
  files.
- **How it was checked:** the game imported from the three images is the
  install, all 193 files byte for byte (`zero.gamedata.import`). Two of
  the documents' names differ in capitals. The maps alike were compared by
  their SHA-256.

## Open questions

- What the program writes, and where: `GameData/SaveGames/` is empty in
  the install looked at.

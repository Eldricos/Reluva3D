# Star Trek: Legacy: the disc and the install

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, read from the English DVD of release 1.0, the folder installed
from it, and the official patches 1.1 and 1.2, by readers written for this
look, each run over every file, record or block of its kind: confirmed in the
sense of [README.md](README.md). What `Legacy.exe` does at run time is from
its code (a linear disassembly), and what was read on the web is published.

## The disc image

`stl.iso`: 1,162,416 sectors of 2,048. One ISO 9660 primary descriptor
(sector 16, volume `Star Trek Legacy`) and the terminator; no Joliet, no UDF
(no `BEA01` or `NSR0x` in 16 to 39). The root holds 10 files, no folders:
long mixed-case names, some with spaces, no `;1`, one extent each.

| Name | First sector | Bytes | What it is |
|---|---|---|---|
| `Data1.cab`, `Data11.cab` | 26, 195,688 | 400,715,776, 1,972,551,361 | The cabinet set |
| `Star Trek Legacy.msi` | 1,161,178 | 2,525,856 | The Windows Installer database |
| `setup.exe`, `Setup.ini`, `0x0409.ini` | 1,161,053, 1,161,177, 22 | 253,952, 1,958, 5,515 | InstallShield 11's launcher, its settings, its English strings |
| `ISScript11.Msi`, `instmsia.exe`, `instmsiw.exe` | 1,160,573, 1,158,848, 1,159,683 | 982,016, 1,708,856, 1,822,520 | The InstallScript engine 3.00.185; Windows Installer 2.0 |
| `Autorun.inf` | 25 | 27 | Runs `setup.exe` |

Every record passes the checks in `src/common/iso9660.cpp`, so `IsoImage`
should read all 10 with `Names::kPrimary` as it is *(inferred)*. `Setup.ini`
says `ScriptDriven=2` (InstallScript MSI), `ScriptVer` 11.0.0.28844,
ProductCode `{287A4E96-AC57-4A19-9B51-C5EED2EAB382}`, PackageCode
`{2A405157-2745-4C6C-A676-753F4665BE78}`, one language (409); `setup.exe` is
linked 2005-04-14 22:11:39 UTC. Both serve only to recognise the disc.

## The Windows Installer database

### How tables are stored

- A compound file of version 3: 512-byte sectors, 64-byte mini sectors,
  cutoff 4,096, 39 FAT and 4 mini-FAT sectors, no DIFAT; the root and 63
  streams, no storages, as 7-Zip also reads it. Names are packed: a UTF-16
  unit from 0x3800 to 0x47FF holds two characters of `0-9 A-Z a-z . _` (low
  6 bits first), 0x4800 to 0x483F one, 0x4840 marks a table.
- `!_StringPool`: u16 code page (1252), u16 flags (bit 15, 3-byte references,
  clear), then u16 length and u16 count for each of 31,271 strings. None is
  64 KiB or more: the long form is untested *(inferred)*. `!_StringData`:
  the strings end to end, 1,082,049 bytes.
- `!_Tables` names 87 tables; `!_Columns` gives each column's type (width in
  the low byte; string, nullable 0x1000, key 0x2000). A table is stored
  column by column; rows = size / row width. An i2 is stored plus 0x8000, an
  i4 plus 0x80000000; 0 is null.

### What the tables say

| Table | Rows | What matters |
|---|---|---|
| Property | 70 | ProductName `Star Trek Legacy`, ProductVersion 1.00.0000, UpgradeCode `{66B30A82-793B-4BA8-A316-B0243B359220}`, ProductLanguage 1033; `PIDTemplate` is InstallShield's default, checked by nothing |
| Media | 2 | DiskId 1, LastSequence 52, `Data1.cab`; DiskId 2, LastSequence 14,529, `Data11.cab`; label `DISK1`; no `#`: neither is embedded |
| Feature | 1 | `Legacy_Multilanguage_Fi`, level 1: nothing is optional |
| Component | 55 | 46 with files: `AllLanguages` (24 root files), `EnglishOnly` (if `ProductLanguage=1033`: `I AM AN ENGLISH FILE.txt`, the registry value), one per folder |
| Directory | 89 | INSTALLDIR is ProgramFilesFolder `\Bethesda Softworks\Star Trek Legacy`; 53 rows below it, 52 paths, of which `Database` gets no file and isn't made: 51 folders |
| File | 14,529 | Attributes 0x4000 in all (in a cabinet: nothing loose); Sequence is the place in the set |
| MsiFileHash | 14,505 | MD5 as four i4: every unversioned file |
| Registry | 1 | HKLM `Software\Bethesda Softworks\Legacy\Settings` `ProductLanguage` = `EN` |
| Shortcut | 3 | `[INSTALLDIR]Legacy.exe`, no arguments, in INSTALLDIR; `Readme.txt`; the uninstaller |
| CustomAction | 15 | InstallShield's own, and `DirectX`, after InstallFinalize, to the script's `InstallDirectX` (`DIRECTX\dxsetup.exe`) |

LaunchCondition, Upgrade, Patch, AppSearch and the like are empty: no serial
or CD-key check. Names are `short|long` or long; DefaultDir `.` is the
parent's; all ASCII, no two paths differ only in case. The 24 versioned
files (the exe and DLLs) have no hash row; the empty
`odf/chunkgen/r_wingeddefender_l_engine.odf` has an all-zero one.
`Binary.InstallScript` is obscured byte by byte; decoded, it is
InstallShield's runtime library but for `InstallDirectX`, with no game logic
*(seen, not traced)*.

## The cabinets

By their headers, folders, files and all 104,026 data blocks, as Microsoft's
published cabinet format lays them out:

| | `Data1.cab` | `Data11.cab` |
|---|---|---|
| Header | `MSCF` 1.3, set 1111, index 0, flags 2 (next `Data11.cab`), no reserve | The same but index 1, flags 1 (previous `Data1.cab`) |
| Folders, blocks, file entries | 18 MSZIP, 12,646, 52 | 1,307 MSZIP, 91,380, 14,478 |
| Largest folder | 109,814,584 bytes, one file | 216,221,380 bytes, one file; up to 1,789 files in one |

- Files are named by MSI File key (`_0BBAB4267F4F4F98ACAAE5B728C7E528`);
  entry *i* of the set is the File row with Sequence *i* + 1. `Data1.cab`'s
  last entry, `animations/STL_interstitial2.bik`, has folder
  0xFFFE and is `Data11.cab`'s first again with 0xFFFD: 52 + 14,478 entries
  are 14,529 files. A block is cut there: `Data1.cab`'s last holds 19,514
  bytes and says 0 unpacked; `Data11.cab`'s first holds the other 12,948 (not
  starting `CK`) and says 32,768. Every other block starts `CK`.
- MSZIP: each block is `CK` and raw deflate for up to 32,768 bytes that may
  copy from the folder's earlier output. So inflated, the cut block joined,
  the split file has its installed MD5. No LZX or Quantum on the disc.

### What unpacking costs

File by file, each from its folder's start, the set inflates 18,012,014,710
bytes; folder by folder, writing files as they come, 3,384,646,953 (summed
from the files' offsets). MSZIP's history is 32 KiB *(published)*, so a
folder needn't be held in memory *(inferred)*.

## The installed tree

The folder supplied is a fresh install of the DVD: its 14,529 files are the
MSI's File rows exactly (none more or less, same case, same sizes), their
MD5s equal MsiFileHash (14,504 of 14,504 non-empty), and all 14,529 equal the
cabinets' contents byte for byte. 51 folders, 3,384,646,953 bytes:

| Folders | Files | Bytes |
|---|---|---|
| `Textures`, `animations`, `sounds` | 3,346, 37, 7,834 | 1,002,363,888, 939,805,520, 925,557,218 |
| `M3D`, `DirectX`, `sol`, the root | 1,203, 40, 67, 25 | 417,610,639, 58,202,042, 13,788,315, 11,446,899 |
| `campaign`, `missions`, `misc`, `ui`, `odf`, `Db` | 16, 38, 36, 47, 1,671, 3 | 3,968,531, 3,190,784, 2,723,478, 2,322,619, 2,030,280, 812,789 |
| `Shaders`, `Sprites`, `AI`, `objectives`, `cursors`, `DbHdrs` | 79, 49, 12, 20, 3, 3 | 512,058, 202,451, 82,726, 16,764, 6,714, 3,238 |

- No first-run files: no settings, saves, logs or patches.
- `DirectX/` is Microsoft's redistributable, for the setup; `binkw32.dll`,
  `d3dx9_27.dll`, `msvcp71.dll`, `msvcr71.dll`, `xinput9_1_0.dll` sit beside
  the game. English only: `I AM AN ENGLISH FILE.txt`, the `_EN.xml` strings.

## What Legacy.exe needs at run time

- **No disc.** `Legacy.exe 0x61efe0`, called once at start-up (`0x47711f`),
  marks byte `0x7cf6e8 + n` for each CD-ROM drive (writes at `0x61f019`,
  `0x61f039`), and nothing reads it. Neither it, `NetworkManager.dll` nor a
  mission DLL imports GetVolumeInformation, DeviceIoControl or `mci*`, and
  there is no SecuROM, SafeDisc or StarForce *(from the code)*.
- **The registry.** `0x478a40` reads HKLM `Software\Bethesda
  Softworks\Legacy\Settings` `ProductLanguage` by a wrapper that opens it
  with RegCreateKeyExA (making it if missing), default `en`, mapped
  case-blind: en 1, ja 2, de 3, fr 4, es 5, it 6, else 0. Otherwise only
  HKCR's URL handler, to open a web page (`0x66eb24`) *(from the code)*.
- **The player's folder.** `0x4679ea` asks for My Documents and `0x467a2d`
  appends `STLSave`. `config.cfg` and `myconfig.cfg` are read just before,
  by bare name (`0x4679c0`, `0x4679cb`); from which folder isn't traced
  *(from the code)*.
- `d3d9.dll` is loaded by path at run time (`0x66c250`) *(from the code)*.
  The shortcut starts the game in its folder: data is found from there
  *(inferred)*.

## Releases

### Signatures

As `reluva --hash` prints them (`src/base/main.cpp`): the MD5 of the first
5,000 bytes (`kDetectionHashBytes`, `src/common/detection.h`) and the size,
then the whole MD5. 1.1's and 1.2's files are from the patches' cabinets.

| Release | File | MD5 (first 5000) | Bytes | Whole-file MD5 |
|---|---|---|---|---|
| 1.0 | `Legacy.exe` | `ba69137eba0564162f2423c8f58da575` | 3,592,192 | `14395a155509f6be878146da9852225a` |
| 1.0, 1.1 | `NetworkManager.dll` | `c18b1c707dee93163cd975c7b3e1e829` | 335,872 | `a76019558cc249bd24d153111a0d99e9` |
| all | `db.pak` | `4cdad12df4644099dd6f3957e2ed3e66` | 2,586,851 | `9411bd8f5df37415c2c21de845655531` |
| all | `I AM AN ENGLISH FILE.txt` | `ff6da2a496bc0d5566098c06ea6929dd` | 44 | the same |
| 1.0 | `Input.map` | `7fa839e1efbd39fdb54168567a953b9c` | 31,883 | `b3fd7ac129342be9e0759202b1ccdf5e` |
| 1.1 | `Legacy.exe` | `b2dfae81f32f005ebdd31ec389fc3116` | 3,584,000 | `f3940a0a85eef4c737a41df16f899565` |
| 1.1, 1.2 | `Input.map` | `15da00af7f971d453c49f6915efeafd1` | 13,158 | `11b49b59cc6e105afed8deeac7fc94ca` |
| 1.2 | `Legacy.exe` | `eb87e13e6fcba4f018afdad77a9f45d8` | 3,584,000 | `853616c05b540bf81afbd6e7b738d2f0` |
| 1.2 | `NetworkManager.dll` | `b898dab051d2dd289cf9246946159c0a` | 278,528 | `6d72d1a97818d7d4fa16388d15fbc2bb` |

- The version resource is never bumped (43.0.0.0 in all three exes; none in
  either DLL). 1.1's and 1.2's exes have one size; their first 5,000 bytes
  differ by the link time (2006-12-06 and 2007-01-29; 1.0 is 2006-11-30).
- `ui/mainmenu.xml` of 1.0 and 1.1 (156,971 and 157,655 bytes) and
  `ui/controls.xml` of 1.1 and 1.2 (102,454 and 102,569) differ only after
  5,000 bytes. No patch changes `db.pak`, a mission, model, texture or sound.

### The patches

| Patch | File (TrekCore's mirror) | Bytes | MD5 (first 5000) | Whole-file MD5 |
|---|---|---|---|---|
| 1.1 | `STL_patch_v1.1.exe` | 5,480,485 | `df06dbd9fac912720775ae8e412c1efb` | `a45d051fa553fb7332bc535ef502b0f2` |
| 1.2 | `STLegacyv1.2.exe` | 5,600,805 | `df06dbd9fac912720775ae8e412c1efb` | `d48cc0e5aeac1bc51df3d11ac59c22bb` |

- 1.1 came out on 8 December 2006, for GameSpy's multiplayer, and 1.2 on 10
  February 2007 *(published)*. 1.2's notes list network, sync, input and
  camera fixes.
- **What each holds**, whole files. 1.1: `Legacy.exe`, `Input.map`, and
  `ui/controls.xml`, `graphicsSettings.xml`, `ingameoptions.xml`,
  `mainmenu.xml`, `xBoxMultiplayer.xml`. 1.2 (15 files): all of 1.1's, four
  byte for byte (`Input.map`, `graphicsSettings.xml`, `ingameoptions.xml`,
  `xBoxMultiplayer.xml`); `NetworkManager.dll`; five changed effects in
  `Shaders/PostProcess` (`ColorBloomH`, `ColorBloomV`, `ColorBrightPass`,
  `ColorGlowH`, `ColorGlowV`); `Shaders/Warp.fx`, byte for byte 1.0's; and
  `STLegacy_1.2_Notes.txt`.
- **The launcher**: InstallShield 11's, its first 253,952 bytes the DVD's
  `setup.exe` but for 11. At 0x3E000 an overlay: `InstallShield`, a u16 count
  (8) at +0x0E, then from +0x2E entries of a 260-byte name, u32 flags, u32 0,
  u32 length, the data obscured byte by byte from +0x138. All 16 decode:
  strings in English and German, the redistributables, a German transform
  (`1031.mst`), `1033.mst`, `Setup.ini` (a plain MSI setup) and the MSI.
  The obscuring, worked out from the data in phase 6, is on
  [installshield-launcher.md](../../../common/installshield-launcher.md#the-format).
- **The MSI** (code page 0) is a product of its own, not a `.msp`
  (ProductCode `{CF937220-C6A5-438F-AB5C-8C7CD5F6DEA3}` and
  `{A0595C97-DB17-429D-AB24-8594019B9A6C}`). Its Media row names
  `#Data1.cab`, a stream in the MSI; INSTALLDIR is 1.0's.
- **Their cabinets are LZX**, not MSZIP: `MSCF` 1.3, set 1111, one cabinet,
  2 folders of type 0x1503 (LZX, a 2 MB window), 128 and 137 blocks.
  Where the published accounts of LZX disagree, these cabinets settled
  it ([lzx.md](../../../common/lzx.md#what-the-data-settled)).

### The DVD

| File | MD5 (first 5000) | Bytes | Whole-file MD5 |
|---|---|---|---|
| `Star Trek Legacy.msi` | `46cf4af579d41603870c7f7835f75dd1` | 2,525,856 | `8cf9c37596f0b222b0bf2671b655cd0b` |
| `Setup.ini` | `0a0c25602498c7d68f22198d8de9f743` | 1,958 | the same |
| `setup.exe` | `df06dbd9fac912720775ae8e412c1efb` | 253,952 | `32895928502eda7801786e5fb96023c0` |
| `Data1.cab` | `ff6489fa2cecb13f3b460270e4f57961` | 400,715,776 | `08fc84d3cc4e24d211bfe9f332cdb8fc` |
| `Data11.cab` | `b2ce3d971000633f2ade509f5027b546` | 1,972,551,361 | `90b0947c237848c0ce3b3a19b86233c5` |
| `stl.iso`, whole | | 2,380,627,968 | `30c793de689aa708e658af4473237054` |

### Editions not seen

- **German**, from Ubisoft, 21 December 2006 *(published)*. The patches'
  German transform was made for it *(inferred)*; its MSI may have a German
  component where this one has `EnglishOnly` *(guessed)*.
- **Direct2Drive's download**: 1.1 is said not to fit it *(published)*; a
  62.6 MB "v1.2" of 23 February 2007 may be its patch *(guessed)*.
- Unknown signatures: such a folder is found as an unknown release and
  warned of ([PLAN.md](../PLAN.md#phases)).

## What Reluva has and lacks

| Need | Reluva has | Lacks |
|---|---|---|
| The ISO | `IsoImage` (`src/common/iso9660.h`): primary tree, single extents, 64-bit offsets | Nothing *(inferred)* |
| A disc as a drive, folder or image | Engines' own, as `Disc` in `src/engines/sith/import.cpp` | A shared one |
| Compound file | `CompoundFile` (`src/common/compound_file.h`; [compound-file.md](../../../common/compound-file.md)) | Nothing |
| MSI tables | `MsiDatabase`, `msiInstalledFiles`, `msiMedia`, `msiFileHashes` (`src/common/msi.h`; [msi.md](../../../common/msi.md)) | Nothing: the patches' tables read the same way |
| Microsoft cabinets | `readCabinetSet`, `CabinetReader` (`src/common/cabinet.h`; [cabinet.md](../../../common/cabinet.md)): a set over cabinets, files or on an image, MSZIP with its history across blocks, LZX, a cabinet held in memory (a database's stream, read out whole) | Reading a stream's cabinet in place, which a 2 MB stream doesn't need |
| LZX (2 MB window) | `LzxDecoder` (`src/common/lzx.h`; [lzx.md](../../../common/lzx.md)): every window and block type, x86 calls | Nothing |
| The patches' launcher | `readInstallShieldLauncher`, `extractInstallShieldLauncherFile` (`src/common/installshield_launcher.h`; [installshield-launcher.md](../../../common/installshield-launcher.md)) | Other flags than 6, not seen |
| A plan's file from a cabinet | `ImportPlan::cabinetSet` and `File::cabinetSetFile` (`src/common/detection.h`): written block by block, in order, to disk | Nothing |
| Detection, a folder's import | `detectFromTable`, `folderLookup`, `addFolderToImport` (`src/common/detection.h`), `reluva --hash` | Nothing |
| Verify Game Files | The release table built in, from `MsiFileHash` and the cabinets for the 24 versioned files and the empty one (`src/engines/stlegacy/release_files.h`; [game-files.md](../systems/game-files.md#checking-it)) | Missing files' names but detection's four, by design |
| Patches | `addToImport`, `addons` (`src/engines/stlegacy/patches.h`; [game-files.md](../systems/game-files.md#patches)): both patches, by their databases' ProductCodes, over the DVD's files, an install's or an imported game's | Nothing |
| Discs Needed, Missing content | | Not needed: nothing stays on the disc, no disc check |

### Cases to document and test

- The split file and its cut block; the empty file's zero hash; the 24
  files with none; `short|long` names; Directory rows with no file.
- `DirectX/`, the setup's, can be left out ([PLAN.md](../PLAN.md#phases), phase 2).
- Files told apart by size alone ([Signatures](#signatures)); patches that
  begin as the DVD's `setup.exe`; LZX in an MSI in an obscured launcher.

## Sources

- The files above, never run; the patches from TrekCore's mirror,
  <https://gaming.trekcore.com/legacy/downloads/STL_patch_v1.1.exe>, <https://gaming.trekcore.com/legacy/downloads/STLegacyv1.2.exe>.
- Microsoft: [Microsoft Cabinet Format](https://learn.microsoft.com/en-us/previous-versions/bb417343(v=msdn.10)),
  MS-MCI <https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-mci/>,
  MS-CFB <https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/>,
  <https://learn.microsoft.com/en-us/windows/win32/msi/database-tables>;
  ECMA-119 for ISO 9660.
- Patches: <https://shacknews.com/article/44950/star-trek-legacy-11-patch>,
  <https://worthplaying.com/article/2007/2/10/news/39692-star-trek-legacy-v12-patch-available-now/>,
  <https://www.gamepressure.com/download/star-trek-legacy-v12-download-patch/z4396b>;
  German release and Direct2Drive: <https://www.pcgames.de/Star-Trek-Legacy-Spiel-34883/>,
  <https://www.pcgames.de/Star-Trek-Legacy-Spiel-34883/Downloads/Zweiter-Patch-zu-Star-Trek-Legacy-online-557022/>.

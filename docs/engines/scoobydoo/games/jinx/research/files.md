# Scooby-Doo! Jinx at the Sphinx: the files on the CD

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From the English GSP CD (its files as copied off the disc) and a full
install made from it by the game's installer. The files were read with
`od`, `strings` and short Python scripts. Nothing was run.

## The game's own files

In the CD's `Jinx` folder. The install folder (`C:\Program Files\The
Learning Company\Scooby-Doo(TM), Jinx At The Sphinx(TM)`) holds the same
files, byte for byte.

| File | Size | MD5 | What |
|---|---|---|---|
| `Scooby.exe` | 847,872 | `642e6c8d492e452d3a9f536c59676775` | The game |
| `Mummy.mms` | 887,171 | `70d4fa79608a4ef53c82f81eabbce144` | MMFW Scripts |
| `HD.MMP` | 11,264,558 | `cd9f8e46d730ceaa8431f186592c2846` | MMFW Pictures |
| `HD.MMA` | 8,225,330 | `223a1e261cdd86f0722bee67dd7396a2` | MMFW Sounds |
| `Mummy_HD.MMF` | 10,557,374 | `de8276401e4f50b74d8cdc2e211b8f51` | MMFW Films |
| `wall640X480.BMP`, `wall800x600.BMP`, `wall1024X768.BMP` | 308,278 / 481,078 / 787,510 | | Desktop wallpapers, not read by the game |

The install adds `TLCRUN.EXE` and `TLCRUN.INI` (TLC's CD launcher: it
checks for `INSTALL\TLC\380849.CD` on the CD and runs the CD's
`SETUP.EXE`) and the uninstaller's files (`UNINSTALL.EXE`,
`UNINSTALL.INF`, `Uninst.isu`).

## The CD's root

| File | Size | MD5 | What |
|---|---|---|---|
| `Mummy.MMP` | 107,393,012 | `f5bdc4a78d263ede974d88ea5d2d7a41` | MMFW Pictures |
| `Mummy.MMA` | 34,870,606 | `b2b1a00cfee97dc6f1a249bd0e9cb526` | MMFW Sounds |
| `Mummy.MMF` | 57,219,822 | `cc1e6fe82f665cba69bcff17d9c75b11` | MMFW Films, 10 films |
| `Mummy_02.MMF` | 168,966,920 | `df816c6f7f7bdfe089e18d0aee5d7e9b` | MMFW Films, 43 films |
| `TLClogo.AVI` | 8,221,184 | `f8f76c402da5f69759ea4654f93d6ca4` | Logo: Microsoft Video 1 (`msvc`), with sound |
| `IBSlogo.avi` | 9,021,440 | `c09483a14f748063b23ac375abc2b30f` | Logo: Microsoft Video 1, with sound |
| `WBlogo.AVI` | 2,180,096 | `c6d9e9b76e8c88776bd460b75e99c68a` | Logo: Cinepak (`cvid`), with sound |
| `Play.exe`, `Setup.exe` | 45,056 | `61cd07ac2fc60c40a91c4df224343e99` | The same program twice: the autorun menu (`AUTORUN.INF` opens `Play.EXE`) |
| `AUTORUN.INF`, `ReadMe.txt` | | | Autorun; GSP's support address |

`INSTALL\` is an InstallShield 5-era setup (`_SETUP.EXE`, `setup.ins`,
`_sys1.cab`, `_user1.cab`). Its `data1.cab` is 469 bytes, so it doesn't
hold the game: the setup copies the `Jinx` folder. `INSTALL\` also has
DirectX 8, QuickTime 5 and Acrobat Reader 4 setups, the readme and a
poster as PDFs, a QuickTime trailer (`Data\werewolf.mov`), wallpapers,
and `Smackw32.dll` and `BINKW32.DLL`. `Scooby.exe` imports neither DLL,
and no string in it names them.

## Scooby.exe

- PE, i386, 5 sections (`.text`, `.rdata`, `.data`, `.tls`, `.rsrc`),
  image base `0x400000`, entry `0x46b211`, linked 2001-09-19 20:49:44.
  Microsoft C++ (RTTI type names `.?AV...@@`).
- Its `.tls` section is, by its name, static thread-local storage
  *(inferred)*. Reluva runs the game with its default loader, which the
  tests' records of it are made with: that leaves a TLS directory as the
  file has it, no index written, no block made, no callback run
  ([the thread's block](../../../../../common/x86/windows.md#the-threads-block-and-static-tls)).
- Imports: KERNEL32 (106 functions), USER32 (72), GDI32 (21), MSVFW32
  (`DrawDibOpen`, `DrawDibDraw`, `DrawDibClose`, `DrawDibSetPalette`,
  `MCIWndRegisterClass`), WINMM (`timeGetTime`). ADVAPI32, SHELL32,
  SHFOLDER and VERSION are loaded by name. VERSION isn't found so,
  though every process has its
  [functions](../../../../../common/x86/windows.md#files-versions-versiondll)
  for a program that imports them, and the records rest on that.
  `DSOUND.DLL` and `DirectSoundCreate` are named as strings, so
  DirectSound is loaded at run time. No DirectDraw or Direct3D.
- Class names: the framework's (`MM2DPlanarView`, `MMEncodedImage`,
  `MMVisualCursor`, `UUBufferedInput`, `UUSwapWordsFromBufferedInput`,
  `UUSoundBytesUncompressFromBufferedInput`, `DecompressFromBufferedInput`
  in `UUEPAC`, `NTAVIMoviePlayer`, `IBState`, `IBEvent`...) and the
  game's (`MummyApplication`, `MummyInteractionScene`, `ScoobyCharacter`,
  `ScoobyPhysicsAnimation`, `ScoobySnackState`, `Ishmael`'s
  `BoatPuzzleAttributesDescription`...).
- One build path: `C:\Projects\SCOOBY\mummy\Mmfw\MMVisualCursor.cpp`.
  One string: `ImageBuilder APFW`.
- Settings in `Scooby.ini`; saved games are `.sav` files. Its messages
  include "Missing CD" and "Reinsert the CD" (`UURecoverableCDFile`).
- Each resource file's errors are named, the same for the four kinds:
  "Bad header", "Bad version number", "Bad time stamp", "Bad checksum",
  and for scripts "Incorrect language in script file '%s'."

## The MMFW resource files: first look

All eight start the same way. Big-endian (`MM`) for pictures, sounds and
films; little-endian (`II`) for the scripts, as in TIFF.

| Offset | Size | What |
|---|---|---|
| `0x00` | 16 | Tag, zero-padded: `MMFW Pictures`, `MMFW Sounds`, `MMFW Films`, `MMFW Scripts` |
| `0x10` | 2 | Byte order: `MM` or `II` |
| `0x12` | 2 | Version: 3 in every file |
| `0x14` | 4 | Differs in every file: the checksum? |
| `0x18` | 2 | 10000 (`HD.MMA`, `HD.MMP`), 3000 (`Mummy.MMF`), 2000 (`Mummy_02.MMF`), 0 (the rest): the first entry's number? |
| `0x1a` | 4 | Two values that look like times (`0x2e0f2ac1` twice in `HD.MMP`; close but not equal in `HD.MMA`): the time stamp? |
| `0x1e` | 4 | |
| `0x22` | 2 | The number of entries, *n* |
| `0x24` | 4 × (*n* + 1) | Each entry's offset in the file; the last one is the file's size |

The entries' counts: `HD.MMP` 1,613; `Mummy.MMP` 2,091; `HD.MMA` 507;
`Mummy.MMA` 1,305; `Mummy_HD.MMF` 4; `Mummy.MMF` 10; `Mummy_02.MMF` 43;
`Mummy.mms` 1,666.

After the offsets: a 2-byte value, then a 32-byte zero-padded name per
entry (`AhmedSzALips_01`, `GCfirstEntryPart01.flm`...). In the films,
there's then a table of each entry's properties, held field by field (all
the entries' values of one field, then the next's): 4 × `01e0 0280`
(480 by 640) in `Mummy_HD.MMF`. The first entry's data starts after it,
at the first offset.

The pictures' entries start with a palette (4 bytes a colour, the first
byte 0?). Their pixels are probably compressed, given the class
`DecompressFromBufferedInput` in `UUEPAC`.

The scripts' file names classes: `Scene`, `Sequence`, `LogicStatement`,
`Clickable`, `InventoryData`, `Dialog`, `ThreeStateButton`,
`DiaryScene`, `MapScene`, `SuspectsAndCluesScene`, `CreditsScene` and
others, about 60 in all.

## Still to find

- Whether the `HD` files are a smaller copy of the CD's `Mummy` files
  (which the names and sizes suggest) or other entries: compare their
  names.
- What the 2-byte value after the offsets is, and the films' property
  table's fields.
- Which of the CD's files the game reads, and in what order: run it.

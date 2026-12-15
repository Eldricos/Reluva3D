# Wheel of Fortune 2003: the first survey (working note)

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

A working note from December 2026, the first study of the retail files
and the executable, made by reading their headers and samples of their
data with `objdump -p`, `strings`, `od` and short Python scripts. Its
facts go to their pages (formats/, systems/) as each is worked out. The
archives, sprites, puzzles and sequences have since been: see
[dat.md](../formats/dat.md), [uap.md](../formats/uap.md),
[puzzles.md](../formats/puzzles.md) and
[sequences.md](../formats/sequences.md), which correct what's guessed
here.

## The copy studied

An English "Wheel of Fortune 2003" CD (Infogrames) and an install made
from it.

- **CD (about 640 MB):** InstallShield 6 set-up (`Setup.exe`,
  `setup.inx`, `data1.hdr`, `data1.cab`, `data2.cab`), `AutoRun.exe`,
  `ReadMe.txt`, `License.txt`, the puzzles (`Regular.bin`, `Bonus.bin`),
  `Data/` (`menus.dat`, `wheel.dat`, `Vanna.dat`), `Video/` (225 AVIs)
  and `DirectX/` (DirectX 8.1's installer).
- **Install:** `Wheel3.exe`, `Regular.bin` and `Bonus.bin` (the same as
  the CD's), `ReadMe.txt`, `License.txt`, `INF1.exe` and `Data` (the
  three archives, the same as the CD's). It has no `Video` folder.
- `ReadMe.txt` asks for Windows 98, Me, 2000 or XP, DirectX 8.1, and a
  display of 800 × 600 in 16-bit colour.

## Files to recognise it by

MD5 of the first 5000 bytes, and size, as `reluva --hash` gives them:

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `Wheel3.exe` | `ee5b48b6e0add5ac18d184f04ded0ebf` | 565248 |
| `Regular.bin` | `d44d2b7756db4d29691add941c3d291f` | 437365 |
| `Bonus.bin` | `82f8d25651cb9ec605635931a48a5779` | 87542 |
| `Data/menus.dat` | `c35687396e18510cca0235115cc31cab` | 10400369 |
| `Data/wheel.dat` | `7a9441d9862d7263ed4d6c46399fd8e0` | 105907440 |
| `Data/Vanna.dat` | `a4758c86836e83c094da0d905e0d5106` | 76970248 |
| `data1.hdr` (CD) | `c6d42534606b0374c450faaee020d557` | 36347 |

The install's `Data` archives are the CD's, so an install and a copy of
the CD's files are both recognised by `Wheel3.exe` and `Data/wheel.dat`;
the CD itself, before it's installed, by `data1.hdr`.

## The program

`Wheel3.exe`: a Windows GUI program, linked by Visual C++ 6's linker
(6.0), its time stamp 25 August 2002, image base 0x400000, entry point
0x426aee, no relocations (it has to have 0x400000), the C runtime built
in. A path left in it, `C:\Work\Wheel3\code\Pc3d\Surface.inl`, and its
messages name its libraries' parts: `LE_DATA_*`, `LE_CHUNK_ID_*`,
`LE_SEQNCR_*`, `LE_GRAFIX_*`, `LI_DATA_*`, `LI_FONTS_*`, `LI_DIRINI_*`,
`LI_MOUSE_*`.

What it imports (200 functions), from its import table:

| DLL | What for |
|---|---|
| KERNEL32 | The C runtime's needs, files, threads and events, `GetPrivateProfileStringA` and `WritePrivateProfileStringA` (INI files, `DirectX.ini` among them), `GetLogicalDriveStringsA`, `GetDriveTypeA` and `GetVolumeInformationA` (finding the CD) |
| USER32 | One window, dialogs, timers, the cursor |
| GDI32 | DIB sections, `BitBlt`, text (`AddFontResourceA`, `CreateFontIndirectA`, `ExtTextOutA`, `GetTextExtentPoint32A`), regions (`CombineRgn`, `ExtCreateRegion`, `GetRegionData`...) |
| ole32 | `CoInitialize`, `CoUninitialize` |
| WINMM | `timeSetEvent` timers, `mmio*` (reading RIFF files itself), `mciSendCommandA` |
| AVIFIL32 | Only `AVIFileInit` and `AVIFileExit` |
| MSVFW32 | `ICLocate`, `ICSendMessage`, `ICClose`: it decodes the AVIs' frames through the codec itself |
| MSACM32 | `acmStream*`: it converts compressed sound itself (the GSM in `Vanna.dat`) |
| DSOUND | Ordinal 1, `DirectSoundCreate` |
| DDRAW | `DirectDrawCreate`, `DirectDrawCreateClipper`, `DirectDrawEnumerateExA` |
| DINPUT | `DirectInputCreateA` |

No Direct3D is imported, though the program reaches DirectX 6's
`IDirect3D3` through DirectDraw, as running it showed
([hosting.md](../systems/hosting.md#what-it-uses-of-windows)); no
ADVAPI32 (so no registry). Of the 200, these aren't
stood in for in `src/emulation/x86/` yet (December 2026):

- KERNEL32: `GetUserDefaultLangID`, `LocalHandle`,
  `GetSystemTimeAsFileTime`, `GetPrivateProfileStringA`,
  `WritePrivateProfileStringA` (the last two are in the `yahtzee`
  engine's own host, not the shared one);
- USER32: `PtInRect`, `IntersectRect`;
- GDI32: `CreateFontIndirectA`, `EnumFontFamiliesA`, `AddFontResourceA`,
  `RemoveFontResourceA`, `GetDIBColorTable`, `GetObjectA`, and the
  regions: `SetRectRgn`, `CreateRectRgn`, `CreateRectRgnIndirect`,
  `GetRgnBox`, `RectInRegion`, `CombineRgn`, `ExtCreateRegion`,
  `GetRegionData`, `OffsetRgn`;
- WINMM: `mmioOpenA`, `mmioRead`, `mmioSeek`, `mmioDescend`,
  `mmioAscend`, `mmioClose`;
- AVIFIL32, MSVFW32 and MSACM32: all of them;
- DDRAW: `DirectDrawCreateClipper`.

Fonts it names: `arial.ttf`, `bnkgothm.TTF` (Bank Gothic) and
`coure.fon`. Its "insert the CD" message is in nine languages, though
the set-up offers only English (`Setup.ini`: `Default=0x0009`).

## The data archives

`menus.dat`, `wheel.dat` and `Vanna.dat` share one layout, read from
their headers and checked on every entry of all three:

- A header of 28 bytes: `Artech` and two zero bytes; four 16-bit
  numbers, 2, 3, 1, 0 (versions? the program's message "Data file "%s"
  is version %u.%u, we need %u.%u" suggests two of them are); a 32-bit
  0; the number of entries (32-bit); a 32-bit number differing in each
  file (a checksum?).
- Then a table of 16 bytes an entry: the data's offset, its size
  unpacked, its type, its size packed. The first entry's data is right
  after the table, and each entry's follows the one before it, to the
  file's end.
- Each entry's data is a zlib stream (`78 da`), inflating to its
  unpacked size: true of every entry of the three files.
- There are no names: the program asks for entries by number, it
  seems.

| File | Entries | Type 1 | Type 3 | Type 8 | Type 12 |
|---|---:|---:|---:|---:|---:|
| `menus.dat` | 1913 | 2 | 1394 | 237 | 280 |
| `wheel.dat` | 6817 | 92 | 5690 | 95 | 940 |
| `Vanna.dat` | 6234 | | | 6234 | |

What each type holds, from samples:

- **1:** a Windows BMP, 800 × 600, 24 bits: backgrounds.
- **3:** a picture of the library's own: 16-bit width, height, x and y,
  then 6 (a kind?), then what look like colour runs. To be worked out.
- **8:** a RIFF WAVE file. `menus.dat`'s and `wheel.dat`'s are PCM, 16
  bits, mono, 22,050 Hz; `Vanna.dat`'s are GSM 6.10 (format 0x31), mono,
  22,050 Hz, 65 bytes a block of 320 samples.
- **12:** a sequence: a compiled script of the library's sequencer,
  naming its source (`seq\doneidle.tmp`, `seq\a010400i.tmp`) near its
  start. The program's chunk names (`LE_CHUNK_ID_SEQ_2DBITMAP`,
  `_SEQ_SOUND`, `_SEQ_VIDEO`, `_SEQ_GROUPING`...) suggest what they hold.

## The puzzles

`Regular.bin` and `Bonus.bin`: a 2-byte number (`Regular.bin` 0xc309,
`Bonus.bin` 0xf401: the number of puzzles?), then the text
`h/l records +reclen+37+2 BYTES`, then fixed-length records of plain
upper-case text padded with zeros ("ALUMINUM FOIL", "GRIDDLE"), each
ending `+` and a zero. Not encrypted. The record's layout is to be worked
out.

## The movies

Every one of the CD's 225 AVIs is Intel Indeo 5 (`IV50`). All but two
have one PCM sound track, 16 bits, 22,050 Hz, mono or (one) stereo.
Their sizes go from 144 × 200 to 800 × 600 (three); the most common are
200 × 200 (45), 400 × 300 (41), 488 × 296 (20) and 420 × 520 (16). The
program names 248 movies (`Video\gameopen.avi`, `Video\ConExp\vanna01.avi`...);
46 of them, the `ConExp` folder and `intro01` to `intro10`, are in
neither the CD nor its setup's header. 23 of the CD's (`surprise.avi`,
some `VFB*` and `VMS*`) aren't named in the program: named another way,
or not used. Setup copies every movie loose from the CD; none is in a
cabinet ([game-files.md](../systems/game-files.md)).

## The set-up

`data1.hdr` and the two cabinets are InstallShield 6's
(`ISc(`, version `0x0100600C`). Reluva's reader takes only version 7's.
Besides the game's files they hold `Ir50_32.dll` (the Indeo 5 codec) and
`Iac25_32.ax` (Indeo audio), which Reluva needn't run.

`INF1.exe` (3.7 MB, March 2002) is Infogrames' product registration, not
part of the game.

# Mysterious Journey II: the hosting trial (working note)

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

A working note from December 2026, before [the plan](../PLAN.md) was
written: can the shipped `Lithtech.exe` run in Reluva's x86 emulator, with
the stand-ins for Windows and DirectX there are? The release is the
English 1.01 one ([files.md](../formats/files.md)).

## How it was run

By a small program made to be thrown away: Reluva's emulator and stand-ins
(`src/emulation/x86/`), about 40 small ones added, no window, and the
game's own command line. Given `+runworld Worlds\NAME`, the engine starts
in that world instead of the logos. The machine was a 2.3 GHz Xeon with
four cores and no GPU.

## What it does

- **Start-up:** reads the archives; writes `CSHELL.DLL`, `CRES.DLL`, the
  effects' library and the font out as temporary files and loads them; then
  `SndDrv.dll` and `l3codeca.acm`. `OBJECT.LTO` and `SRES.DLL` follow when a
  world starts. The first picture comes after 0.5 to 0.8 seconds.
- **The logos** (The Adventure Company, Detalion, Jupiter), then the menu,
  at 1024 by 768.
- **New Game,** clicked, starts the world `INTRO` and its opening film,
  which the engine draws.
- **All 27 worlds** start and draw, given on the command line, with no
  crash in 45 seconds each.

No game had used Reluva's Direct3D 8 before.

## What was missing

| Where | What |
|---|---|
| C runtime | `ldexp`, `frexp`, `_isnan`, `_finite`; `_findfirst` and the rest; `_set_new_handler`; `wcscmp`, `wcscpy`, `wcsncpy`, `wcscat`, `wcslen`, `wcstombs`; `_mbsinc`, `_mbscmp`, `_mbsicmp`, `_mbstrlen`, `_mbsncpy`; `_ftime`; `_rmdir`; `_sopen`, `_read`, `_write`, `_lseek`, `_close`, `_setmode`; `operator new[]`; `__RTDynamicCast`, which `src/emulation/x86/msvcr7.cpp` has for a later runtime |
| Visual C++'s old streams | the game's own `msvcirt.dll` was loaded in their place |
| KERNEL32 | `GetTempPathA`, `SetErrorMode`, `CreateDirectoryA` |
| GDI32 | `SetTextCharacterExtra`, `GetTextCharacterExtra`, `AddFontResourceA`, `RemoveFontResourceA`, `GetGlyphOutlineA` for the game's own font |
| ole32 | `CoCreateGuid` |
| The emulator | room for native functions: 16,384 were given, as the usual 4,096 are too few |

Asked for by name but never called, so left out: `fscanf`, `getc`,
`__pioinfo`, `__badioinfo`, `GetSystemDirectoryA`, `DefDriverProc`,
`GetDriverModuleHandle`.

## What was wrong

- **Characters aren't blended.** Their vertices have weights for up to
  four bones (vertex formats 0x116, 0x118 and 0x11a,
  `D3DRS_VERTEXBLEND` 1 to 3), which the stand-in ignores.
- **The keyboard doesn't reach the game in a world.** The game gives
  DirectInput a data format with no objects and no list. The stand-in takes
  that for a mistake, and the game gives the keyboard up. The mouse works
  in the menu.
- **Slowness feeds itself.** At 1.4 frames a second the Airfield's steam
  took 380 million instructions a frame, against 9 million at a steady 30.

## Speed

The emulator ran 400 to 500 million instructions a second. Millions of
instructions a frame, in the first seconds of each world:

| World | | World | |
|---|---|---|---|
| `AIRFIELD` | 7.6 to 9.2 | `NOMAD` | 11.75 |
| `ANSALAVILLAGE` | 4.83 | `ORACLEDECOY` | 1.93 |
| `ANSALAVILLAGE_NIGHT` | 6.56 | `OUTRO` | 2.69 |
| `BEACH` | 2.55 | `OVERRIDECHAMBER` | 2.56 |
| `CHEMAYSCABIN` | 1.08 | `PRISON` | 0.45 |
| `CRASHEDSPACESHIP` | 7.57 | `PROMENADE` | 4.93 |
| `CRASHEDSPACESHIPEXTERIOR` | 7.42 | `SHUTTLEBAY` | 4.48 |
| `EMPTYORACLEROOM` | 4.31 | `TRANSAITOWER` | 13.85 |
| `GALEASWRECKSLOWER` | 9.57 | `TRANSAIVILLAGE` | 4.77 |
| `GALEASWRECKSUPPER` | 15.27 | `UNDERWATERPORT` | 9.52 |
| `INTRO` | 1.42 | `WINDMILLS` | 4.14 |
| `MUSEUM` | 1.13 | `WINDYLABYRINTH` | 2.31 |
| `NEUTRALZONE` | 4.55 | `WOODS` | 2.03 |
| `NEUTRALZONE_SUNSET` | 6.66 | | |

Drawing is what takes the time. Ansala Village ran at 13 frames a second
with four threads filling triangles, 76% of the samples in
`dx::Draw::rasterize`.

What the worlds ask of Direct3D 8: one or two pixel shaders in 23 of them,
cube textures in 17, no vertex shaders.

**On the GPU path,** run by Mesa's software Vulkan, one frame of Ansala
Village was the same to the pixel over 98.06% of the picture, and 74 of its
786,432 pixels were more than 8 levels of 255 apart. How fast a real GPU
draws it wasn't measured.

## What wasn't tried

Listening to the sound, any puzzle, going from one world to another,
saving and loading, and any play longer than a few minutes.

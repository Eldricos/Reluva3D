# Wheel of Fortune 2003: running Wheel3.exe in the emulator

> **Status:** partial · **Code:** `src/engines/artech/host/`, `src/engines/artech/tools/run.cpp` · **Checked against:** the English release's `Wheel3.exe` run in Reluva's x86 emulator, its frames looked at, and its code · **Confidence:** seen, not traced unless marked

## Overview

The plan's spike ([PLAN.md](../PLAN.md), Phase 4): the game's own
program, as it shipped, run in Reluva's x86 emulator
([docs/common/x86/](../../../../../common/x86/README.md)) on an import of
the CD. It gets through its start-up and the CD's check, shows the
copyright screen, plays its two intro movies (Infogrames', then Artech
Studios') and draws the main menu, at the game's own speed. Nothing is
played yet: there's no window, no input and no sound out
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## How it works

### What it uses of Windows

The program draws in 3D, though it imports no Direct3D
([first-survey.md](../research/first-survey.md#the-program)): it asks
`IDirectDraw4` for DirectX 6's `IDirect3D3` (`0x45cf4b`), and draws through
`IDirect3DDevice3`, with `IDirect3DViewport3`, `IDirect3DMaterial3` and
`IDirect3DTexture2`; light states, not DirectX 7's render states, set
the ambient light (`0x44a095`). It keeps the screen's changed parts in
GDI regions (`CreateRectRgn`, `CombineRgn`, `GetRgnBox`, `0x44b28e` on),
intersected with the clip list of a DirectDraw clipper (`0x438522`).

It reads its movies itself: the AVI's chunks with WINMM's `mmio`
functions, then the frames through the Video for Windows codec manager,
`ICLocate` for an Indeo 5 (`IV50`) decompressor (`0x451710`), and
`ICSendMessage` with `ICM_DECOMPRESSEX_QUERY`, `_BEGIN`, `ICM_DECOMPRESSEX`
and `_END` (`0x451ae2`, `0x451878`, `0x452d2d`, `0x453267`), into 16-bit
RGB at the display's bits (`0x4516a1`). Before that it sends Indeo's own
message 0x5001 with a 0x70-byte block marked `IV50` (`0x451a96`),
Indeo's decoding options: what each field means isn't known, and the
movies come out right without it. Its sounds go through the audio
compression manager (`acmStreamOpen`, `0x44761d`), for `Vanna.dat`'s
GSM 6.10 voice.

### Its start-up, as run

1. It reads `Path0`, `Path1` and so on from `wheel.ini` beside the
   program (`0x44fad0`), and with none, its own folder.
2. It makes its window, DirectInput's keyboard and mouse, and a thread
   that waits on DirectInput's event.
3. It adds four fonts from the Windows folder with `AddFontResourceA`
   (`arial.ttf`, `impact.TTF`, `lcdd.TTF`, `bnkgothm.TTF`) and looks for
   their faces with `EnumFontFamiliesA`, keeping the font it asked for
   when a face isn't listed (`0x444600`). Its installer puts none of them
   there ([game-files.md](game-files.md)).
4. It looks, from C: to Z:, for a CD-ROM drive (`GetDriveTypeA` 5)
   whose volume label is `WHEEL3` (`0x40d050`), and takes its `DATA\`
   and `VIDEO\` folders from there. Without one it asks for the CD ("You
   must have the Wheel of Fortune 2003 CD-ROM in your drive") and, if
   cancelled, ends.
5. A multimedia timer's callback (`0x437740`) counts ticks and pulses an
   event; the main thread waits on it for its frames' timing
   (`0x4376f0`).
6. It shows the copyright screen, plays `Video\Infogrames.avi` and
   `Video\artech.avi` (6.0 and 7.1 seconds), then draws the main menu:
   Normal Game, Solo Game, Tournament, Career Statistics, Contestant
   Exam, with Options, Help and Exit.

## In Reluva

- **The process:** `src/engines/artech/host/game_process.cpp`
  (`GameProcess`): 256 MB of memory, the program loaded at its own
  address, the game's folder as drive C: (writes kept in a save folder)
  and as drive D:, a CD-ROM labelled `WHEEL3`, so the check passes with
  the import. Its threads are host threads; DirectX, DirectInput and
  DirectSound are the shared stand-ins.
- **`reluva-tool artech run <game folder> <save folder> [-seconds N]
  [-frames <folder>] [-calls N]`** runs it with no window: for N seconds
  (30 if not given), saving a frame a second as PNGs, then says how many
  instructions ran, how many frames were shown, the last N calls to
  stand-ins (repeats of one of the last four counted, not listed), and
  why it stopped: the first function nothing stands in for, by name.
- **What the shared stand-ins gained for it:** INI files
  (`win32_profile.cpp`), GDI's regions (`win32_region.cpp`), `mmio`
  (`win32_mmio.cpp`), Video for Windows' codecs on Reluva's Indeo 5
  decoder (`win32_vfw.cpp`), fonts by `LOGFONT`, rectangles,
  `PulseEvent` as Windows has it between three threads or more, DirectX
  6's interfaces, and a clipper's clip list
  ([windows.md](../../../../../common/x86/windows.md),
  [directx.md](../../../../../common/x86/directx.md)).
- **Not yet:** `acmStreamOpen` answers as Windows does with no codec for
  the format, so Vanna's voice isn't heard; the fonts' files aren't read
  and text is in Reluva's built-in font. Both are for Phase 5.

## Sources and checks

- **Where the facts come from:** runs of `reluva-tool artech run` on an
  import of the English CD, the calls each made, and `Wheel3.exe`'s code
  at the addresses given, read with `reluva-tool pe-disasm`; Microsoft's
  documentation of the Windows and DirectX functions.
- **How it was checked:** the frames a 60-second run saved, looked at:
  the copyright screen at 1 second, the intros' frames, and the main
  menu from 14 seconds, as the movies' 13 seconds put it. The shared
  stand-ins have tests: `common.unit.windows_media` and
  `common.unit.indeo`.

## Open questions

- What Indeo's message 0x5001 asks of the codec: its block's fields.
- Whether the game's text is drawn with GDI or its own fonts: what its
  `CreateFontIndirectA` fonts are for.

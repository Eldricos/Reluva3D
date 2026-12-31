# Windows 3.1 graphics and audio: plan

## Goal

Give Reluva's shared code the graphics and audio systems that games for
Windows 3.1 (1992 to about 1996) used, so an engine for one can start
from them. No game is added here. Done means:

- the era's picture, animation, sound and music formats decode through
  the shared code, for engines that reimplement a game;
- the era's Windows calls (GDI, the palette, WinG, MCI, wave and MIDI
  output) work for programs Reluva hosts;
- each has its tests, and its page in `docs/common/`.

The audit below was read from the code at `5e437594`, before any phase,
and its rows are kept up as phases are done.

## What's there now

No supported game is a 16-bit Windows program. The nearest is Ultimate
Yahtzee, whose disc README describes a Windows 3.1 installation
([its sources](engines/yahtzee/REVERSE_ENGINEERING.md#sources)). Its
executables are 32-bit, so on Windows 3.1 they would need Win32s
*(inferred)*. Reluva has only been checked against Windows 95 for it.

### Graphics

| System | Now | Missing for the era |
|---|---|---|
| Bitmaps (`src/image/bmp.cpp`) | 1, 4, 8, 16, 24 and 32 bits, RLE4 and RLE8 ([page](common/graphics/bitmaps.md)) | Nothing known |
| Icons and cursors | ICO, CUR and their resources, with masks and hotspots ([page](common/graphics/icons.md)) | Nothing known |
| Metafiles | A WMF player ([page](common/graphics/metafile.md)) | Regions, flood fills, turned text |
| Fonts | A built-in bitmap font; TrueType with hinting; Windows' FNT and FON files, bitmap and vector ([page](common/graphics/windows-fonts.md)) | Nothing known |
| Resources | 32-bit PE files (`src/common/pe.cpp`) and 16-bit NE ones ([page](common/ne.md)) | Nothing known |
| GDI (`src/emulation/x86/win32_gdi.cpp`, `src/emulation/x86/win32_gdi_era.cpp`) | Bitmaps of every depth, blits, shapes, brushes, clipping and text, where an engine asks ([page](common/x86/windows.md)) | Regions that aren't rectangles; mapping modes but `MM_TEXT`; dithered brushes; RLE DIBs |
| GDI, Yahtzee's own (`src/engines/yahtzee/gdi.cpp`) | 1- and 4-bit DIBs, `LoadBitmapA`, `CreateBitmap`, `CreateDIBitmap`, `SetDIBits`, `SetPixel`, `DrawTextA`, `SetSystemPaletteUse` | Nothing new, but no other engine can use it |
| The system palette | One shared by windows, with its messages and animation ([page](common/graphics/system-palette.md)) | `UpdateColors` |
| WinG (`src/emulation/x86/wing.cpp`) | `WING32.DLL`, for every hosted Win32 program ([page](common/x86/wing.md)) | `WING.DLL`, for 16-bit programs; the halftone palette's own order |
| DISPDIB | Nothing | All of it, for 16-bit programs |

DirectDraw, Direct3D and Glide came later and need nothing here.

### Video

| System | Now | Missing for the era |
|---|---|---|
| AVI (`src/video/avi.cpp`) | Cinepak, Microsoft Video 1, Microsoft RLE and uncompressed pictures, palette changes, and sound in every format of a WAV's ([page](common/video/avi.md)) | Indeo 2 and 3 |
| QuickTime for Windows (`src/video/mov.cpp`) | MOV files with Cinepak or uncompressed pictures, and PCM, IMA ADPCM, A-law or mu-law sound ([page](common/video/mov.md)) | Nothing known: `src/video/quicktime.cpp` ([page](common/video/quicktime.md)) reads the Animation, Video and Graphics codecs |
| FLIC, Smacker | Both decode | Nothing known |
| Video for Windows' calls | `MCIWnd` in part; MCI's `avivideo` ([page](common/x86/mci.md)); `ICOpen`, the `ICDecompress` calls and `DrawDib` with codecs ([page](common/x86/video-compression.md)); `AVIFile` ([page](common/x86/avi-file.md)) | Nothing known |

### Audio

| System | Now | Missing for the era |
|---|---|---|
| WAV (`src/audio/wav.cpp`) | PCM, IMA and Microsoft ADPCM, A-law, mu-law ([page](common/audio/wav.md)) | Nothing known |
| Creative VOC | A reader ([page](common/audio/voc.md)) | Creative's own ADPCM |
| MIDI files | A reader for `.mid` (formats 0 and 1) and `.rmi`, and a sequencer ([page](common/audio/midi.md)) | Nothing known |
| MIDI synthesis | [FM](common/audio/fm.md), and samples from a DLS file or a [SoundFont](common/audio/soundfont.md) | Nothing known; an engine that plays MIDI offers the player's own file, as SimAnt does |
| WINMM's MIDI (`src/emulation/x86/midi_out.cpp`) | `midiOut`, `midiStream` and the Mapper, where an engine asks; else no device ([page](common/x86/midi-out.md)) | `midiConnect` |
| WINMM's wave output (`src/emulation/x86/wave_out.cpp`) | Opening, writing, reset, volume, callbacks; where an engine asks, pause, position and loops ([page](common/x86/wave-out.md)); needs host threads | Nothing known |
| Simple sounds (`src/emulation/x86/play_sound.cpp`) | `sndPlaySound` and `PlaySound`, from files, memory and resources ([page](common/x86/play-sound.md)) | The system's own sounds |
| MCI (`src/emulation/x86/mci.cpp`) | `cdaudio`, `waveaudio`, `sequencer` and `avivideo`, by numbers and words ([page](common/x86/mci.md)) | Recording; movies in full screen |
| CD audio, mixing, joystick, timer | All there | Nothing known |

LEGO Island also asks for MIDI streams, and is told there's no device
([running.md](engines/legoisland/systems/running.md)). It still is: a
device is there only for an engine that makes one.

### Running 16-bit programs

Reluva can host a Windows 3.1 game only if it's a Win32s program. The
processor those run on is 32-bit and flat ([cpu.md](common/x86/cpu.md)).
There is [one for 16-bit code](common/x86/cpu16.md) and
[a loader](common/x86/ne-loader.md) for its programs, with
[`KERNEL`](common/x86/win16.md),
[`USER` and `GDI`](common/x86/win16-windows.md) and
[`MMSYSTEM`](common/x86/win16-multimedia.md) for the calls two games make.
Most games of the era are 16-bit, so either their engines are
reimplemented, using phases 1 to 3, or they're hosted, which also needs
phase 7.

## Design

- **The work is in host-neutral classes.** A palette, a drawing routine or
  an MCI device takes C++ values, never emulated addresses. The Win32
  stand-ins read arguments and call it; 16-bit ones can do the same later.
  Reimplemented engines use the classes directly.
- **Existing homes:** pictures in `src/image/`, drawing and palettes in
  `src/graphics/`, sound in `src/audio/`, movies in `src/video/`,
  stand-ins in `src/emulation/x86/`. No new top-level folder.
- **Hosted games keep what they have.** What changes an answer a program
  gets (a MIDI device now there, a palette message sent) is opt-in for
  each engine, so the committed engine test records stay as they are.
- **Damaged files fail with an `Error`.** Every reader is tested on
  files cut short and sizes that overflow.

## Phases

Each phase is a pull request of its own, one format or API a commit, with
its tests in `tests/common/` and its page in `docs/common/`.

1. **Pictures, fonts and resources** (done):
   - RLE4 and `BITMAPCOREHEADER` in the bitmap reader;
   - an NE reader: its resources by type and name, strings included;
   - an ICO and CUR reader, which the launcher's icons then use, and so
     find icons in 16-bit programs too;
   - FNT and FON fonts, drawn to CLUT8 and RGBA32;
   - a WMF player, which the help file reader then uses. Its lines, shapes
     and brushes are the drawing routines phase 4 gives GDI.
2. **Sound files and MIDI music** (done):
   - Microsoft ADPCM, A-law, mu-law and VOC;
   - the MIDI file reader, and a sequencer with tempo, looping, seeking,
     pausing and position, playing through the mixer;
   - one synthesizer interface with two players behind it: FM on an
     emulated OPL3 (the default), and samples through the DLS synthesizer,
     from the player's own SF2 or DLS file;
   - Windows 3.1's two-part MIDI files, which carry the music twice, for
     base-level devices (channels 13 to 16) and extended ones (1 to 10):
     one part is played, never both.
3. **Movies** (done, but for Indeo 2 and 3, which wait for their published
   descriptions, as the pages listed below couldn't be reached):
   - in AVI: uncompressed frames, Microsoft RLE, ADPCM sound, palette
     changes, and Cinepak named only in `strf`;
   - Indeo 3, then Indeo 2;
   - the MOV container and its three codecs, resource forks flattened as
     Windows' files have them;
   - the shared movie player takes whatever the AVI reader decodes.
4. **GDI and the palette** (done, but for Yahtzee's):
   - the general part of Yahtzee's GDI moves to the shared one, in a commit
     that changes no behaviour, Yahtzee's tests passing before and after.
     It waits for a copy of the game, which those tests need;
   - the missing drawing, brushes, 1- and 4-bit bitmaps and clipping;
   - the system palette as its own class: static colours, realizing,
     its messages, and animation.
5. **MCI, wave and MIDI output** (done):
   - MCI's core taken out of the CD audio stand-in: devices, aliases,
     the string parser, errors, notification;
   - `waveaudio`, `sequencer` and `avivideo` on phases 2 and 3;
   - `midiOut`, `midiStream` and the Mapper on phase 2's synthesizers;
   - `sndPlaySound`, `PlaySound`, and the rest of `waveOut`;
   - `ICOpen` and the `ICDecompress` calls, and `DrawDib` with a codec.
     `AVIFile` waits for a game that needs it.
6. **WinG** (done): `WING32.DLL` for Win32s programs, on phase 4's bitmaps
   and palette, its halftone palette and brush included. DISPDIB is 16-bit
   only, so all of it waits for phase 7.
7. **Hosting 16-bit programs** (next), on a branch of its own, as laid out in
   [its section](#hosting-16-bit-programs).

Phases 1, 2 and 3 don't depend on each other, but for ADPCM sound in
AVI, which needs phase 2's decoder. Phase 5 needs 2 and 3, and
phase 6 needs 4. Phase 7 needs all of them, but for its first two steps.

## Hosting 16-bit programs

It can be done: a Windows 3.1 program runs in documented 16-bit protected
mode, shares one address space, and gives way to others only when it asks
for a message, so none of the host threads' switching is needed. It's
larger than the other phases together *(guessed)*.

**A processor of its own.** The 32-bit one (`src/emulation/x86/cpu.cpp`)
has no 16-bit addressing, far calls or `LDS` and `LES`, and treats memory as
flat throughout, its block cache and JIT included. Adding segments there
would put every hosted game at risk and cost it speed. So 16-bit code gets
a separate interpreter, sharing the arithmetic and x87 code where that can
be taken out with no change to either. It starts without a cache or JIT:
these games were made for processors of tens of MHz.

Its steps, each ending in something tested:

1. **The processor:** 16-bit addressing and stacks, selectors with bases
   and limits, far calls and returns, `ENTER`, and the 386's 32-bit
   operands, which later 16-bit programs use. The disassembler reads 16-bit
   code too. Done ([page](common/x86/cpu16.md)).
2. **The loader:** NE segments, imports by ordinal and name, exports, and
   entry thunks (`MakeProcInstance`). Done
   ([page](common/x86/ne-loader.md)).
3. **`KERNEL`:** global and local heaps with movable blocks, tasks, files,
   resources, profile files; the DOS and DPMI interrupts programs call
   themselves. Done for what SimAnt and SimFarm call
   ([page](common/x86/win16.md)).
4. **`USER` and `GDI`:** 16-bit handles, messages and structures over the
   windows and drawing there are, with Pascal calls and far pointers. Done
   for what SimAnt and SimFarm call ([page](common/x86/win16-windows.md)).
5. **`MMSYSTEM`, `MSVIDEO`, `WING.DLL`, `DISPDIB.DLL`** over phases 3 to 6.
   `MMSYSTEM` is done for what SimAnt and SimFarm call
   ([page](common/x86/win16-multimedia.md)); the others wait for a game
   that needs them.
6. **A real game:** SimAnt for Windows (Maxis, 1.34 of 1992). The calls it imports
   decide which are written first: 51 of `KERNEL`'s, 105 of `USER`'s, 32 of
   `GDI`'s, 5 of `SOUND`'s, and `MMSYSTEM`'s if it finds it. `reluva-tool
   ne-info` lists them. Done: it's in the launcher, as
   [`simant`](engines/simant/README.md). What isn't SimAnt's own, the input,
   picture, files and help, is shared for the next game
   ([page](common/x86/win16-host.md)).

Not included: Windows' 386 device drivers (VxDs), and programs that write
to the hardware themselves. DOS games are another matter altogether.

## Left out

Until a game needs them: recording (`waveIn`, `midiIn`), OLE, printing,
pen input, Ultimotion, MPEG boards such as ReelMagic, and authoring
systems (Macromedia Director, ToolBook), which would be engines of their
own.

Neither graphics nor audio, but there too: setup disks'
[compressed files](common/ms-compress.md) (`.EX_`, `.DL_`) and
[Windows Write documents](common/winwrite.md).

## Testing

- **Decoders:** files built in code, never a game's, with expected pixels
  and samples worked out from the format's description. Where FFmpeg can
  decode the same format, frames are compared with it by hand, as was done
  for Cinepak, and the page says so.
- **Calls:** the stand-ins called as a program would, as
  `common.unit.windows` does, on a clock the test sets.
- **MIDI:** the events sent and their times, exactly; the synthesizers by
  pitch and level, not by ear alone.
- **Regressions:** every engine's tests before and after phases 4 and 5.
  The game-files tests need the games, so they're run by someone who has
  them: Yahtzee, LEGO Island, Jedi Knight, Need for Speed III, LEGO Alpha
  Team and Jinx at the Sphinx.
- **What tests can't show:** how a real Windows 3.1 looked and sounded.
  Such details stay *(published)* until compared with a recording.

## Sources to work from

Each page records what it used. Code is written new from these, within
[CONTRIBUTING.md](../CONTRIBUTING.md)'s rules.

- **Windows:** Microsoft's published Windows 3.1 SDK manuals, among them
  the
  [Multimedia Programmer's Guide](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/microsoft/windows_3.1/Microsoft_Windows_3.1_SDK_1992/PC30253-0492_Multimedia_Programmers_Guide_199204.pdf),
  and its
  [MIDI authoring guidelines](https://learn.microsoft.com/en-us/previous-versions/ms706219(v=vs.85)).
- **WinG:** the
  [WinG Programmer's Reference](https://rndtrash.github.io/windows-3.11-c-playground/docs/wing/wing4k9t.htm),
  which has a section on DISPDIB.
- **Movie codecs:** MultimediaWiki's pages on
  [Microsoft RLE](https://wiki.multimedia.cx/index.php/Microsoft_RLE),
  [Indeo 3](https://wiki.multimedia.cx/index.php/IV31),
  [Indeo 2](https://wiki.multimedia.cx/index.php/Indeo_2),
  [QuickTime RLE](https://wiki.multimedia.cx/index.php/Apple_QuickTime_RLE),
  [RPZA](https://wiki.multimedia.cx/index.php/Apple_RPZA) and
  [SMC](https://wiki.multimedia.cx/index.php/Apple_SMC), and on the
  [MOV container](https://wiki.multimedia.cx/index.php/QuickTime_container).
  How complete each is gets checked before its codec is started. One that
  can't be written from its sources is put off, not guessed at.

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-23 | 16-bit programs are to be hosted: phase 7, after phases 1 to 6, on a branch of its own | Most games of the era are 16-bit; the rest is useful without it, and it's a large piece of work of another kind |
| 2026-12-23 | A separate 16-bit processor, not a mode of the 32-bit one | The games hosted now can't be broken or slowed by it |
| 2026-12-23 | MIDI plays on FM by default | It works with nothing to install, and is how many PCs of the time sounded |
| 2026-12-23 | The OPL3 is [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3), in `third_party/`, LGPL 2.1 or later | Accurate, and a licence that can be used under GPL 3; writing one is much work for no gain a player hears |
| 2026-12-23 | FM instruments are a set of our own, or one whose licence is checked | Windows' own driver's instruments can't be copied |
| 2026-12-23 | Sampled instruments come from a SoundFont (SF2) or DLS file the player chooses in the settings; none is included | Commits are limited to 1 MB a file, and the small sets found are over it: [TimGM6mb](https://www.github.com/FluidSynth/fluidsynth/wiki/SoundFont) is about 6 MB |

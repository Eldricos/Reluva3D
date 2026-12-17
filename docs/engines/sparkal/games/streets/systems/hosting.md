# Streets of SimCity: running Streets.exe in the emulator

> **Status:** partial · **Code:** `src/engines/sparkal/host/`, `src/engines/sparkal/tools/host.cpp` · **Checked against:** the English CD's `Streets.exe` and `SMACKW32.DLL` run in Reluva's x86 emulator, and their code · **Confidence:** seen, not traced unless marked

## Overview

The plan's hosted spike ([PLAN.md](../PLAN.md#phases)): the game's own
program, `Streets.exe`, run as it shipped in Reluva's x86 emulator
([docs/common/x86/](../../../../../common/x86/README.md)), with the CD's
`SMACKW32.DLL`. It gets through its start-up, plays the intro movie in
its television, shows its title and a driver's screen and comes to the
main menu, drawn by its own code: DirectDraw in 640 by 480 at 8 bits, the
movie through Smacker and GDI. Playing it, from its menus to driving,
is [playing.md](playing.md).

## How it works

### What it imports

`Streets.exe` (3,400,192 bytes, linked 22 October 1997 by the linker of
Visual C++ 5, 62,068 relocations) imports DirectDraw, DirectSound,
DirectPlay (by ordinal), `smackw32.DLL` (17 functions by ordinal),
Glide 2 (`glide2x.dll`, 37 functions), OpenGL and GLU, WINMM (timers,
joysticks and `mmio`), MSACM32 (`acmMetrics` only), VERSION,
comdlg32, WSOCK32 and the usual KERNEL32, USER32, GDI32 and ADVAPI32
*(confirmed)*. `SMACKW32.DLL` (66,560 bytes, 23 September 1996) asks for
0x400000 as the program does, and is relocated; it imports WINMM's
`waveOut`, for when it isn't given DirectSound.

Of the 145 functions nothing stood in for at first, 45 are now the
shared emulator's or the host's, nearly all because a run called them
([In Reluva](#in-reluva)): among them DirectPlay's two and WSOCK32's
`htonl` and `ntohl`, for the network game ([network.md](network.md)),
and `WinHelpA`, for F1. Another 41 are the OpenGL stand-in's, served
when the game is run with its OpenGL renderer: OpenGL's 35 and GLU's
one, with GDI's five for OpenGL's pixel formats ([opengl.md](opengl.md)).
The other 59 weren't called in the menus, in a drive or in a network
game: Glide's but one, which Reluva's `glide2x.dll` serves when the game
is given a board ([glide.md](glide.md)); WSOCK32's other 15; and WINMM's
eight `waveOut` functions, for Smacker without DirectSound.

### Its start-up, as run

1. It asks MSACM32 for the size of the largest format any codec has
   (`acmMetrics`, `ACM_METRIC_MAX_SIZE_FORMAT`), only if it hasn't kept
   one yet, and keeps it at 0x68fe44 (0x51caa0) *(from the code)*.
2. It looks for its CD: it lists the drives (`GetLogicalDriveStringsA`),
   asks each one's type (`GetDriveTypeA`) and opens `smk\intro.smk` on
   the CD-ROM drive, D: here. Pictures only the CD has, such as
   `bmp\dash\`, it reads from there later; the rest from its own folder.
3. It makes a temporary file in its own folder (`GetTempFileNameA` with
   no prefix and a number of 0, so one is made, 0x531ce3)
   *(from the code)*, which it opens. What it keeps there isn't known.
4. It adds the font `fonts\Hatten.ttf` (`AddFontResourceA`) and makes
   fonts of it (`CreateFontA`), and of Arial
   ([playing.md](playing.md#the-games-text)).
5. It reads `streets.cfg`, `input.cfg` and `tweak\sim3d.twk`; on a first
   run none is there. `streets.cfg` is written when it exits.
6. It asks Glide how many 3dfx boards there are (`grSstQueryBoards`).
   With none it goes on with its software renderer. `-o` and a digit
   on its command line choose instead: 0 software, 1 Glide, 2 OpenGL
   ([opengl.md](opengl.md#choosing-it)).
7. It reads its own version (`GetFileVersionInfoA`, `VerQueryValueA`,
   0x470f90) and sets it in a line of text with the memory it finds
   (`GlobalMemoryStatus`).
8. It lists its folders' files (`FindFirstFileA`), counts the joysticks
   (`joyGetNumDevs`, and `joyGetPos` for each of 16), and reads a value
   or two with `GetPrivateProfileIntA` and `GetPrivateProfileStringA`.
9. It makes a palette of 256 black entries, PC_RESERVED and PC_NOCOLLAPSE,
   selects it into its window's context and realizes it, then one of
   PC_NOCOLLAPSE entries the same way: the screen's colours cleared for
   its own *(inferred)*.
10. It makes its window, takes the screen (`SetCooperativeLevel`) and
    sets a display mode of 640 by 480. Offered only modes of 16 bits or
    more it destroys its window, saves `streets.cfg` and exits with code
    0: it needs 8 bits.
11. It makes its primary surface and a clipper on its window, and draws
    `bmp\tvIntro.bmp`, a television, on the screen through DirectDraw.
12. It starts DirectSound (`DirectSoundCreate`, a buffer, `Play`) and
    hands Smacker its DirectSound (`SmackSoundUseDirectSound`).
13. It plays `smk\intro.smk` into the television ([below](#the-intro-movie)).
14. It loads the weapons, each a DLL of its own: `weapons\guns.dll`,
    `mine.dll`, `missile.dll`, `oilslick.dll` and `smoke.dll`.
15. It shows the game's title, then a driver's screen (Lance Camshaft in
    one run, B. A. Buchanan in another), then the main menu in the
    television: New Game, Load Game, Player's Choice, Network and Car
    Factory, written with `DrawTextA`
    in the Hatten font, with an Exit button beside. Its sounds are WAV
    files it reads through `mmio`.

### The intro movie

The game plays its movies with Smacker into a buffer on its window's
device context (`SmackBufferOpen`), not into a DirectDraw surface. For
each frame (0x53b760) *(from the code)*:

- when the movie has a new palette, it gives it to the buffer
  (`SmackBufferNewPalette`, 0x53b7be); if the buffer can't take all 256
  colours, it remaps the movie's colours to the buffer's
  (`SmackColorRemap`, 0x53b7e3);
- it decodes the frame (`SmackDoFrame`), gets its window's device
  context and blits the parts that changed (`SmackToBufferRect`,
  `SmackBufferBlit`).

`SMACKW32.DLL` decides what the buffer can take from the screen: its
depth and planes, `NUMCOLORS` (`GetDeviceCaps`), `GetSystemPaletteUse`
and the system palette (`GetSystemPaletteEntries`). With twenty colours
Windows keeps, it makes a palette of the movie's colours, PC_NOCOLLAPSE,
selects and realizes it into the window's context, and blits each
frame with `StretchDIBits` and DIB_PAL_COLORS. Told 256 colours, it
remapped the movie to the system palette instead, and the movie came
out in the system palette's greys.

On an 8-bit screen in DirectDraw's fullscreen, the window's context
draws on the screen itself, so the movie lands inside the television
that DirectDraw drew, in the colours its palette set.

The movie is 436 by 324 pixels, 1,218 frames at 15 a second (81
seconds), by its header *(confirmed)*.

## In Reluva

- **`src/engines/sparkal/host/game_process.h`, `.cpp`
  (`sparkal::GameProcess`):** the emulated machine and Windows process.
  - Drive C is the imported game's folder, the program in `C:\`, its
    writes kept apart in a save folder; drive D is the same folder as
    the CD, labelled `STREETS`. Smacker's and the program's threads run
    on threads of this machine.
  - DirectX, DirectSound, DirectInput and the joysticks are the shared
    emulator's, with 8-bit modes of 640 by 480, 800 by 600 and 1024 by
    768 added.
  - What only this game asks: `acmMetrics` (MS ADPCM's format, 50
    bytes, as the largest) and Glide's `grSstQueryBoards`, which finds
    no board, so the software renderer is used; with the Renderer
    setting on 3dfx, Glide on a Voodoo Graphics instead
    ([glide.md](glide.md)); on OpenGL, `-o2` on the command line and
    the OpenGL stand-in ([opengl.md](opengl.md)).
  - The shared DirectPlay, its network given by the engine, and the
    scheduler's turn for a starved thread, for the game's network
    thread ([network.md](network.md)).
- **The shared emulator** gained what the run needed, for any program
  ([windows.md](../../../../../common/x86/windows.md)): temporary files,
  `CopyFileA`, `.INI` files, the heap's checks, the user's locale,
  `FatalAppExitA`, font files, `DrawTextA`, file versions (moved there
  from the NFS host), `mmio`, `NUMCOLORS` as an 8-bit screen has it, the
  palette last realized as the screen's colours, and a window's GDI
  drawing on DirectDraw's primary surface while a program has the screen.
- **`reluva-tool sparkal host <game folder>`** (`src/engines/sparkal/tools/host.cpp`):
  loads the two and runs them for `-seconds` (30), then says how far
  they got: the modules, what nothing stands in for by DLL, the first
  frame, and where it stopped, with the last stand-ins called (and the
  last instructions, with `-trace count`) if it failed. `-files` lists
  each file opened, `-calls` each stand-in called, `-shots folder` writes
  a frame in each `-every` (30) as PNG, `-args` sets the command line
  and `-save folder` where it writes; the last frame is written there as
  `last-frame.png`. `-net` plays on this machine's network, and
  `-join host[:port]` adds a host to look for
  ([network.md](network.md#in-reluva)). The help the game asks for, F1's,
  is said (`[help]`), with its file and command.
- **The speed:** about 150 million instructions a second on the machine
  it was tried on; the movie shows about 13 of its 15 frames a second,
  and the menu about 75 frames a second.
- **Done differently** ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)):
  Arial is this computer's, or Liberation Sans; colours are realized
  entry for entry, Windows' twenty kept colours not put back.

Playing it in Reluva's window, with input and sound, is
[playing.md](playing.md).

## Sources and checks

- **Where the facts come from:** the program and the DLL run in the
  emulator, with `reluva-tool sparkal host -files -calls`, and their
  code where marked: the import tables, `Streets.exe`'s calls to
  Smacker by ordinal matched to `SMACKW32.DLL`'s export names, and its
  disassembly at the addresses given. Microsoft's documentation of each
  function stood in for.
- **How it was checked:** runs of 130 seconds on the English CD
  imported, their frames written out and looked at: the television, the
  movie in colour inside it, the drivers' screen and the main menu.
  `sparkal.unit.host` checks the host's own stand-ins and modes;
  `common.unit.windows` and `common.unit.drives` the shared ones.

## Open questions

- What the temporary file made at start-up holds, and when it's
  removed (the C runtime's, [playing.md](playing.md#temporary-files),
  go when closed).
- Which of the program's values `GetPrivateProfileIntA` and
  `GetPrivateProfileStringA` read at start-up, and from which file.

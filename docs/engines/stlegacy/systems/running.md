# Star Trek: Legacy: running the game's own code

> **Status:** partial · **Code:** `src/engines/stlegacy/host/`, `src/engines/stlegacy/missions/`, `src/engines/stlegacy/tools/` · **Checked against:** the program, its network library and the 38 mission DLLs of 1.0, 1.1 and 1.2, run in Reluva's x86 interpreter, never natively; nothing run on Windows · **Confidence:** confirmed unless marked

## Overview

The game is compiled code throughout: the program, `Legacy.exe`, its
network library, `NetworkManager.dll`, and the missions, each a pair of
DLLs. Whichever [way](../PLAN.md#two-ways-to-play-it) plays it, the
missions run in Reluva's x86 interpreter; in way B the program does too.
Phase 3's probes ran that code as far as it goes today, to size each way
before the large shared work:

- what each module imports that nothing in Reluva stands in for, counted
  by the loader before anything runs;
- the program and its network library loaded and started, the process
  set up as a host would, until the first call nothing stands in for;
- each mission's two DLLs loaded as the program loads them, against the
  game's side made up, through the handshake, the rules registering and
  the script's start.

"Confirmed" on this page means seen running in the interpreter, which
runs the game's own instructions; what the stand-ins answer (files, the
registry, the made-up game) is Reluva's, not Windows'. Addresses are
1.0's, unless a release is named.

## How it works

### What the program calls

`Legacy.exe` and `NetworkManager.dll` import 671 functions in 1.0 (504
and 167). Of them, with every stand-in of Reluva's shared code and its
own [MSVCP71](../../../common/x86/msvcp71.md), these are bound to
nothing, by `reluva-tool stlegacy start -imports` and
`reluva-tool media-needs -unbound`, which agree (a host may add stand-ins
of its own: `yahtzee`'s has comdlg32's three):

| DLL | `Legacy.exe` imports | `NetworkManager.dll` imports | Not stood in for |
|---|---|---|---|
| MSVCP71 | 130 | 40 | none: Reluva's own DLL has the 145 different functions, 25 of them in both |
| d3dx9_27 | 23 | | none: [the stand-in](../../../common/x86/d3dx9.md) has the 23 ([below](#d3dx9s-23)) |
| binkw32 | 10 | | none: [the stand-in](../../../common/x86/bink.md) has the 10 |
| MSVCR71 | 120 | 72 (65 in 1.2) | none |
| USER32 | 89 (86 in 1.1 and 1.2) | | none |
| GDI32 | 25 | | none |
| SHELL32 | 4 (3 in 1.1 and 1.2) | | none |
| comdlg32 | 3 | | none |
| ole32 | 1 | 3 | none |
| imagehlp | 1 | | none |
| KERNEL32, ADVAPI32, WINMM | 56, 5, 9 | 18 (17 in 1.2), 5, 1 | none |
| DINPUT8, DSOUND, COMCTL32, WS2_32 | 1, 1, 1, 5 | WS2_32 28 (25 in 1.2) | none |
| NetworkManager | 20 | | none: they bind to the game's own DLL |
| **All** | **504 (500)** | **167 (156)** | **none in any release** |

- **Calls in Windows and the C runtime:** the 17 of 1.0 (16 in 1.1 and
  1.2, without `ShellExecuteA`) that nothing stood in for are now in the
  shared stand-ins, as Microsoft documents them for a program with no
  desktop of its own ([windows.md](../../../common/x86/windows.md#windows-xps-calls-providexpcalls)).
  What the program does with each, by its code *(from the code)*:
  - `SetSystemCursor`, eight calls: four set the arrow, wait, I-beam and
    working pointers to cursors loaded from files (0x4788a9 to
    0x4788c5), four set them back to the system's own (0x478915 to
    0x478931); no result is looked at. `LoadImageA` reads no files, so
    the cursors are null, and the stand-in fails each first four as
    Windows would; the host's pointers stay as they are either way.
    The start makes the first four *(confirmed)*.
  - `GetIconInfo` and `GetObjectW` (0x656743, 0x656760) turn the
    window class's cursor (`GetClassLongW`, 0x658561) into a texture
    for the Direct3D device, whose result is ignored (0x658570);
    `GetIconInfo` fails, as a cursor is only a number in Reluva.
  - `DrawTextExA` (0x5fa258, 0x5fa3ac, 0x5fb9db, 0x5fba99),
    `EnumFontsA` (0x5f8cae, looking for `bkant`, 0x74d590, its callback
    0x5f8a80, which Reluva's list of `System` alone never calls) and
    `DPtoLP` (0x5f8776) are among the windows near the file boxes' code
    (0x5f5887, 0x5f5afd), the map editor's *(inferred)*.
  - `ShellExecuteA` opens a web page (`web_page`, `won_login`,
    0x60a094; 1.0 only), its result unused; `ShellExecuteExA`
    (0x66eba7) opens a file, on failure keeping `GetLastError`'s
    answer; `ExtractIconW` (0x65be07) gives the program's icon for its
    window class when it has none. None runs anything.
  - `CoCreateGuid` (0x5adf11, 0x5c000c) makes identifiers, the second
    in a message of type 8 *(inferred)*.
  - `system` (0x66ffd7) and the library's `_execv` (0x1000fd05) would
    run programs, their results unused; neither runs one.
  - `swscanf` reads an address as `%d.%d.%d.%d` (0x10002971, the format
    at 0x10042634).
  - `UnDecorateSymbolName` (0x66e160) is given only the names of
    `Legacy.map`'s lines (0x66e3b5, its message at 0x6eff30), and the
    release has no such file.

  comdlg32's three are the map editor's file boxes, which play doesn't
  open *(inferred)*. None but `SetSystemCursor` is called in the start
  so far.
- **What isn't imported:** Direct3D 9 is only named: the program loads
  `d3d9.dll` from the system folder itself (0x66c250) *(from the code)*,
  and finds Reluva's [stand-in](../../../common/x86/direct3d9.md) by that
  path ([below](#direct3d-9)) *(confirmed)*. `AVIFIL32.dll` and `IMM32.dll` are names
  among the import table's names (0x729db8) that no import descriptor
  uses: left by the linker *(inferred)*, so Video for Windows isn't
  needed.
- **COM:** `NetworkManager.dll` holds the IDs of DirectPlay 8's peer,
  its addresses and its TCP/IP and IPX providers, and of DirectPlay
  Voice's client and server, ten in all, none of which Reluva has; they
  are for network play. `Legacy.exe` holds DirectSound 3D's listener and
  buffer and DirectInput 8's, which Reluva has. DirectInput 8 is there
  only once the host asks for it (`provideVersion8`).
- **The libraries beside the program,** if they ran: the game's own
  `msvcp71.dll` imports 93 functions from MSVCR71, of which Reluva's
  MSVCR71 lacks 17; `d3dx9_27.dll` 31 of its 166 imports have nothing
  (11 of GDI32's, 19 of msvcrt's, one of KERNEL32's), and it holds the
  IDs of Direct3D 9's texture and volume texture, which Reluva's
  Direct3D 9 has; `binkw32.dll`'s 122 all
  bind, and its 18 delay-loaded imports of `mss32.dll`, the Miles Sound
  System, which it would load when one is first called, are neither
  stood in for nor in the install (from its delay-import table; none of
  the other files has one).
- **The missions:** each script imports 57 or 61 functions of KERNEL32,
  all stood in for; each rule set the same 57 and 17 to 290 of its
  script's exports, which bind once the script is loaded (all 19 pairs,
  in every release).
- **The setup's DirectX:** `DXSETUP.exe` 9 of its 129 imports,
  `DSETUP.dll` 3 of 110 and `dsetup32.dll` 9 of 156. Reluva doesn't run
  it.

Direct3D 9 and D3DX9 are stood in for, drawing nothing; drawing is the
plan's phase 7, DirectPlay 8 and Voice its phase 10
([PLAN.md](../PLAN.md#phases)).

### D3DX9's 23

Where 1.0 calls each, through its thunks at 0x67eb9c to 0x67ec20
(`reluva-tool pe-disasm`; *from the code*), and whether it needs a
device. Reluva's [D3DX9](../../../common/x86/d3dx9.md) has all 23: the
11 that need none, and the 12 that take an `IDirect3DDevice9` or make,
fill or read its textures, on Direct3D 9's
[recording device](../../../common/x86/direct3d9.md):

| Function | Called at | Needs a device |
|---|---|---|
| `D3DXCheckVersion` | 0x659b84, with (32, 27) | no: stood in for |
| `D3DXDebugMute` | 0x5651df | no: stood in for |
| `D3DXMatrixMultiply` | 0x55d040, 0x55d05d, 0x55e41f, 0x55e439, 0x55e9fa, 0x55ea17, 0x569c00, 0x569c1a, 0x5834f3 | no: stood in for |
| `D3DXMatrixInverse` | 0x569e30, 0x569e74, 0x580a89; the first with no determinant (0x569e26) | no: stood in for |
| `D3DXMatrixTranspose` | 0x569e49, 0x569e81 | no: stood in for |
| `D3DXMatrixLookAtLH` | 0x55cca8, 0x55f265, 0x580528 | no: stood in for |
| `D3DXMatrixOrthoLH` | 0x5552da, 0x55cce6, 0x562679, 0x58056d | no: stood in for |
| `D3DXMatrixPerspectiveLH` | 0x55f2e5 | no: stood in for |
| `D3DXMatrixPerspectiveFovLH` | 0x55527b, 0x562648 | no: stood in for |
| `D3DXVec3Project` | 0x55d2e6, every pointer given | no: stood in for |
| `D3DXGetImageInfoFromFileInMemory` | 0x5664b3, before 0x5664dd's texture | no: stood in for |
| `D3DXCreateTextureFromFileInMemory` | 0x59bd66, 0x59c635 | yes: the device, which makes the texture |
| `D3DXCreateTextureFromFileInMemoryEx` | 0x5664dd | yes |
| `D3DXCreateCubeTextureFromFileInMemory` | 0x59c5f9 | yes |
| `D3DXCreateVolumeTextureFromFileInMemory` | 0x59bfe3, 0x59c617 | yes |
| `D3DXCreateCubeTexture` | 0x59c70a | yes |
| `D3DXCreateVolumeTexture` | 0x59c7cd | yes |
| `D3DXFillTexture` | 0x59be61, 0x59c8de | yes: a texture's levels, locked |
| `D3DXFillCubeTexture` | 0x59c75f | yes |
| `D3DXFillVolumeTexture` | 0x59c22a, 0x59c822 | yes |
| `D3DXFilterTexture` | 0x59be7b, 0x59c244, 0x59c770, 0x59c833, 0x59c8ef | yes: a texture's levels |
| `D3DXSaveTextureToFileA` | 0x564922, 0x59beb1, 0x59c280, 0x59c926 | yes: a texture, read back |
| `D3DXCreateEffect` | 0x568a0d | yes: the device, which the effect draws with |

The textures made, filled and filtered together (0x59bd66 to 0x59c926)
are the textures the program makes itself, whose files are DDS
([graphics.md](../research/graphics.md#textures)) *(inferred)*: each is
read from `Textures\DDS\Procedural\` (0x6da038) if it's there, and only
made, filled with a 0x80004 (`D3DX_FILTER_BOX | D3DX_FILTER_DITHER`)
filter and saved as DDS (4) when it isn't *(from the code)*. The
release has them, so the start fills and saves none *(confirmed)*.

In the start *(confirmed)*: 146 textures from files, 36 effects, none
failing; no texture filled, filtered or saved. The effects' methods
called: `GetDesc`, `GetTechnique`, `GetTechniqueDesc`,
`ValidateTechnique` (99 techniques, from 0x568b9d), `GetPass`,
`GetAnnotationByName`, `GetString`, `GetInt`, `GetBool`,
`GetParameter`, `GetParameterByName`, `GetParameterBySemantic`,
`GetParameterDesc`, `IsParameterUsed`, `SetValue`, `GetVectorArray`,
`SetVectorArray`, `SetTechnique`, `Begin`, `BeginPass`, `EndPass`,
`End` and `OnResetDevice`. Each effect's `#include`s go through the
program's `ID3DXInclude` (`Open` at 0x566f30, `Close` at 0x566940),
which reads the file by its name alone, and `_WIN32` is defined for it
(0x6d7488) *(from the code)*.

### Direct3D 9

What the program asks of the [recording device](../../../common/x86/direct3d9.md)
*(confirmed)*, unless marked:

- **Choosing the device,** by a framework of the DirectX SDK's sample
  kind *(inferred, by its window class `Direct3DWindowClass` and the
  order of its calls)*: the adapter's identifier, its modes in
  X8R8G8B8 and R5G6B5 (A8R8G8B8, X1R5G5B5 and A1R5G5B5 have none), each
  device type's caps (0x66d5f5; only the hardware one is there), the
  back buffers each display format takes (0x66d193), the depth formats
  D16, D32, D15S1, D24X8, D24S8 and D24X4S4 (0x66c8de; D16, D24X8 and
  D24S8 there) and their multisampling (0x66c983, 0x66ca58), then the
  program's own acceptance callback (called at 0x66d1ec), whose reads
  weren't traced.
- **`CreateDevice`** (0x659596) for the hardware device on window
  0x10014, with flags 0x46: hardware vertex processing, multithreaded,
  the FPU's precision kept. The framework then reads the back buffer's
  description and the device's caps (0x659624).
- **The program's own caps reads** *(from the code)*: `Caps2`'s dynamic
  textures (0x45b61f), for the movie texture: `D3DUSAGE_DYNAMIC` in the
  default pool if so, managed if not; `RasterCaps`' anisotropy
  (0x5660ac), and if so `MaxSimultaneousTextures` (0x56609e), at most
  5, samplers given `MaxAnisotropy` (0x5660a5) as their
  `D3DSAMP_MAXANISOTROPY`. No shader version is read: each technique's
  `ValidateTechnique` decides. The device answers as a card of 2006
  with shader model 3, so every one passes.
- **Made:** 155 textures, 2 cube and 1 volume, 87,101,556 bytes in all;
  4 surfaces (3 in 1.2); 28 vertex and 27 index buffers; 1 vertex
  declaration; no shaders, state blocks or queries.
- **The device's methods called** over the run: render and sampler
  states, textures, the declaration and the FVF, streams and indices,
  the viewport, render targets and the depth buffer (set and got),
  `Clear`, `DrawIndexedPrimitive`, `DrawPrimitiveUP`, `StretchRect`,
  `SetGammaRamp`, `GetDeviceCaps`, the `Create...` methods of what's
  made, and `Present`. The effects' passes are begun between them
  ([D3DX9's 23](#d3dx9s-23)). None the device lacks is called.

### Bink's 10

Reluva's [stand-in](../../../common/x86/bink.md) answers them with its
own decoder. What the program does with each *(from the code)*:

- `BinkOpen(path, 0x2000)` (0x45bda9), the path from its file system
  (0x650d70). If the movie is `MadDocSoftware.bik` (0x6b36c4) with fewer
  than 1,200 frames (0x45bdde), the program calls `exit(0)`: a check
  that the file wasn't replaced *(inferred)*; the release's has 1,235.
  It then sets the volume, `BinkSetVolume(bink, 0, setting × 1638.4)`
  (0x45be67, the factor at 0x6b36c0), so the setting's 20 steps reach
  32,768, and starts its movie thread (`SetEvent`).
- The texture the movie is copied into (0x45b5f0) is made for its size,
  one level, dynamic if the card can (`D3DUSAGE_DYNAMIC`), in the first of
  A8R8G8B8, R8G8B8, R5G6B5 and X8R8G8B8 the device takes, and cleared to
  opaque black.
- The movie thread (0x45b410), while the game runs: `BinkWait`
  (0x45b586); when it gives 0, `BinkDoFrame` in a critical section
  (0x45b3f1); then, unless `FrameNum` (+0xc) is `Frames` (+8),
  `BinkNextFrame` (0x45b439); then `Sleep(5)`. `FrameNum` equal to
  `Frames` ends the movie, so it counts from 1 *(inferred)*.
- Each frame shown (0x45b850): the texture's top level locked,
  `BinkDX9SurfaceType` of its surface (0x45b8b6), and
  `BinkCopyToBuffer(bink, bits, pitch, Height, 0, 0, type | 0x80000000)`
  (0x45b8da).
- `BinkClose` (0x45b815), also when the texture can't be made
  (0x45bdf4).
- `BinkSetSoundSystem(BinkOpenDirectSound, DirectSound)` (0x451ab2) once
  its DirectSound is made, and with 0 on shutting down (0x4508ea); the
  program never calls `BinkOpenDirectSound` itself.

The 37 movies in `animations\` all decode with Reluva's decoder to their
last frame, 29,841 frames (`reluva-tool idtech3 bink-decode`)
*(confirmed)*. The start plays the five logo movies `IntroMovies.xml`
lists, `stl legal pc.bik`, `Zenimax.bik`, `Paramount.bik`, `gamespy.bik`
and `MadDocSoftware.bik`, once Direct3D 9 is made, then opens `intro.bik`
behind the main menu, again and again
([sound-and-movies.md](../research/sound-and-movies.md#bink))
*(confirmed)*; why it's opened again isn't traced.
In the hosted program the movies are silent for now, as `GameProcess`
has no mixer.

### Loading and starting the program

As `reluva-tool stlegacy start` sets it up: drive C: is the game's
folder, holding the program, and the current folder; what the program
writes goes to a save folder of the host's, where `My Documents` and
`WINDOWS\TEMP` are made, as the program asks for My Documents without
`CSIDL_FLAG_CREATE` (0x4679f0) *(from the code)*. HKLM
`Software\Bethesda Softworks\Legacy\Settings` holds `ProductLanguage` =
`EN`, as the setup writes it. There's no network: `WSAStartup` says so.
The clock counts 50,000 instructions a millisecond, from a fixed date,
so that each run goes the same way.

Reluva's MSVCP71 is loaded first, where there's room (0x20000, 45,056
bytes), then `NetworkManager.dll`, at its base, 0x10000000, and
`Legacy.exe`, which has no relocations, at 0x400000; they take 348,160
and 4,460,544 bytes of memory (1.1: 348,160 and 4,448,256; 1.2: 286,720
and 4,448,256). As on Windows, the DLLs' start-ups run before the
program's. `NetworkManager.dll`'s C runtime start-up calls `malloc`,
`__dllonexit` and `_initterm`, and the first of its static constructors
(0x10040d20) makes a `std::string` holding `\` at 0x1004d15c with
MSVCP71's `basic_string(const char *)`, the call where the start stopped
before Reluva had MSVCP71 (returning to 0x10040d30; 1.2's to 0x100364d0).

The start then runs on, the same on Reluva's runtimes as on the game's
own ([below](#past-msvcp71-on-the-games-own-runtimes)), in this order
*(confirmed)*:

- the C runtime's start-up; the program's static constructor looks for
  three files, `unsupportedextension_mapedit`,
  `unsupportedextension_voicechat` and `hardcore`, in the current folder
  (`_access`, 0x47358c to 0x4735cf;
  [program.md](../research/program.md#the-sync-log));
- `WinMain` looks for a window of class `LegacySplash` and one titled
  "Star Trek: Legacy" (the calls returning to 0x4678f0 and 0x467905),
  makes the splash (`CreateWindowExA`, to 0x467871), and looks again;
- it lists the folder it runs in, and every folder under it, from
  0x66ab50: the game's folders and the save folder's `My Documents` and
  `WINDOWS`, together, as Windows would show them
  ([windows.md](../../../common/x86/windows.md#drives-adddrive));
- it asks for My Documents (`SHGetFolderPathA`, CSIDL 5, at 0x4679f0),
  makes `STLSave` there, and looks for `shell.set` in it;
- it reads `ProductLanguage` eight times (0x623ab8, 0x623ad2), and sets
  `PATH` to the old one with the current folder's `AI` and `Missions`
  after it: `(null);C:\\AI;C:\\Missions;`, as the host has no `PATH`
  and the current folder is `C:\`; and prints "NDEBUG defined." for a
  debugger;
- it reads the three headers of `DbHdrs\` (`DbSoundDefs.h`,
  `DbMusicDefs.h`, `DbSoundGroupDefs.h`), `config.cfg`, `db.pak`, the
  three string tables (`Dynamic_Localized_Strings_EN.xml`,
  `LabelMap_EN.xml`, `Objectives_Localized_Strings_EN.xml`), `RTS_CFG.h`,
  `ART_CFG.h`, `ADLOG_CFG.h`, `game_cfg.h` and `input.map` (1.1 and 1.2
  also look for `dev_input.map`), and looks for `Legacy.map` beside the
  program and for `user.map`, neither there. `myconfig.cfg`, absent,
  isn't opened;
- it lists the folders of its file system's table (the searches from
  0x6289f2), the 20 of them again under `sounds\voiceover\`, as the
  table is read past its end
  ([program.md](../research/program.md#files-and-folders));
- it calls `DirectInput8Create`, loads four cursors from files
  (`LoadImageA`, which reads no files, so they are null) and sets the
  system's pointers to them (`SetSystemCursor`, 0x4788a9 to 0x4788c5;
  1.1 0x478a79, 1.2 0x4790a9), which changes nothing on the host;
- it looks for `Admiral.PRF`, not there, by Reluva's MSVCP71's `ifstream`;
  draws 256 numbers from `rand` (0x59b112); starts two threads at
  0x61e9f0 (1.1 0x61caf0, 1.2 0x61cc30; from 0x61eceb), the first of
  which waits (`WaitForMultipleObjects`, 0x61e527), the second not yet
  run; and reads `misc\light.dat` (0x57f448) between them;
- it asks USER32 for its multiple monitors' calls by name
  (0x65358e to 0x6535f9), calls `InitCommonControls` (ordinal 17,
  0x6599e1) and `SystemParametersInfoA` three times (0x659a0a to
  0x659a81), and loads `winmm.dll` from the system folder (`LoadLibraryW`,
  0x659b13), which is Reluva's WINMM, and gets its `timeBeginPeriod`
  (0x659b25).

Then, with Direct3D 9, D3DX9 and Bink stood in for *(confirmed)*:

- `D3DXCheckVersion(32, 27)`, the Direct3D and D3DX versions it was built
  for (0x659b84), is TRUE; were it not, the program would report
  "Incorrect version of Direct3D and/or D3DX." (0x6ed0e8) *(from the
  code)*;
- it loads `d3d9.dll` from the system folder (`LoadLibraryW` of
  `C:\WINDOWS\SYSTEM\d3d9.dll`, 0x66c2c4, from 0x66c250, by way of
  0x66c3a0; 1.1 0x66a714, 1.2 0x66a814), and asks for `Direct3DCreate9`
  and the seven `D3DPERF_` functions (0x66c2f7 to 0x66c37a); with no
  `d3d9.dll`, 0x659c49 returns 0x80040901, and the graphics engine's
  start (0x56f1b0) logs "Could not start Mad3D graphics engine."
  (0x6b5b40), shows `UI_GRAPHICS_STARTUP_ERROR_MESSAGE` in a message box
  (0x479c2f) and calls `exit(0)`, as it did before the stand-in
  *(confirmed)*;
- it makes its window, of class `Direct3DWindowClass` (0x65bfe4), chooses
  and makes its device ([above](#direct3d-9)), and reads its 36 effects,
  each with its `#include`s, and the textures they and the shell name:
  `Textures\DDS\Procedural\`'s four, the fonts' sprites and pages, the
  sprite tables, the damage and weapon textures, the `sol\` maps' list
  and the shrapnel models;
- it starts three threads more: 0x61e9f0 twice more, 0x4cc870, and the
  movie thread, 0x45b410 ([Bink's 10](#binks-10)); reads `Db\`'s three
  tables, `events.dat` and `IntroMovies.xml`;
- it presents its first frame after 422,271,461 instructions (1.1
  420,363,834; 1.2 420,410,363): the first logo movie, `stl legal pc.bik`.
  Each movie frame is 9 to 11 draws, the movie's texture through
  `ScreenGeometry.fx`'s `RenderDiffuseTex` and three of the
  `PostProcess` effects' passes (`ColorBloomH`, `ColorBloomV`,
  `ColorBrightPass`);
- after the fifth movie, at frame 3,948, about 700 million instructions
  in, the main menu: `ui\mainmenu.xml` and its dialogs, the music
  (`sounds\music\ST_LegacyMainMenu.ogg`), `intro.bik` behind it, and
  `Textures\RGB\C_Standard_1024x768.tga`. A menu frame is 32 or 33
  draws, all `RenderDiffuseTex`, and 0.93 million instructions.

It runs on, drawing the menu, until the probe's limit: at 4 billion
instructions, 7,439 frames presented (1.1 7,396; 1.2 7,393), 155,875
draws, 22,405,251 stand-in calls; the same in two runs of 1.0 (the limit
is on instructions). With `-limit 16000000000`, 20,281 frames, the menu
the same throughout, `intro.bik` opened five times by then, as the menu
loops it ([Running it, by a script](#running-it-by-a-script)). Nothing
waits for input it doesn't get: the menu is drawn by the program's own
loop, unpaced.

Before MSVCR71's `FILE` held its number (for `_filelength`, 0x6280df),
the first frame came 7.3 million instructions sooner, 414,990,309 in 1.0,
and 7,437 frames by the limit.

Before Direct3D 9 was stood in for, the start ended at that message box
and `exit(0)`, after 83,068,061 instructions (1.1 82,190,593; 1.2
82,241,103), and before D3DX9's version check was, it stopped at
`D3DXCheckVersion`, after 82,152,966 instructions (1.1 81,275,498; 1.2
81,325,958).

Before Reluva's folder listing showed the game's files beside the save
folder's, the start stopped at a fault, `mov esi,[ecx+8]` at 0x47220a
(1.1 0x4722fa, 1.2 0x4729ba), after 27,354,403 instructions: its listing
of `C:\` held only the save folder's two folders, and ECX, the method's
first argument, an object it would look up "id" (0x6b5098) in, was null
*(from the code)*. With the listing fixed and before the Windows calls
were there, it stopped at `SetSystemCursor`, after 82,109,708
instructions (1.1 81,232,240, 1.2 81,282,700).

### Past MSVCP71, on the game's own runtimes

`-own` loads the game's own copy of a DLL in Reluva's place, which the
hosted game won't do ([PLAN.md](../PLAN.md#decisions)); it shows what
comes after.

- **The game's `msvcp71.dll`,** on Reluva's MSVCR71: its start-up stops
  after 1,718 instructions and 48 stand-in calls, at MSVCR71's
  `___unguarded_readlc_active_add_func` (returning to msvcp71.dll+0x167a),
  in every release.
- **The game's `msvcr71.dll` and `msvcp71.dll`:** the C runtime first
  asks `GetProcAddress` for KERNEL32's `FlsAlloc` and kin,
  `InitializeCriticalSectionAndSpinCount` and
  `IsProcessorFeaturePresent`; then the program's start opens the same
  files in the same order as on Reluva's runtimes, and goes the same
  way, more slowly: on 1.0, its first frame after 1,009,888,884
  instructions, 6,293 frames by the limit of 4 billion, the menu's the
  same 32 or 33 draws.
  Before Direct3D 9's stand-in, it showed the same message box, and the
  game's own `exit` then ran on, and the program faulted at 0x66d684
  (1.1 0x66ba94, 1.2 0x66bbd4), reading +0x58 of a null object, after
  145,137,700 instructions (1.1 140,367,424; 1.2 140,518,141): one of the
  program's static destructors on an object the failed graphics start
  never made *(inferred)*. Before D3DX9's stand-in, this run stopped at
  `D3DXCheckVersion`, after 144,180,151 instructions (1.1 139,409,875;
  1.2 139,560,542).

### The missions' interface

As `Legacy.exe` loads a mission *(from the code)*: the script
(`<name>S.dsl`, at 0x41af70), then its `ScriptExtendInterface` called
with the game's `ScriptInterface` and 0x54, cdecl (`add esp,8` at
0x41b0c9), which must return 0x54 (0x41b0cf); then the rules
(`<name>R.drl`, 0x41ac80), whose `DllMain` registers them; then the
script's `ScriptInit` (0x41ae80), skipped if it isn't exported
(0x41aebd). The rules' start-up reads `p_WORLD`, which only
`ScriptExtendInterface` sets, so the order matters *(inferred)*.

`reluva-tool stlegacy mission` does the same against the game's objects
made up: the 420 slots of `ScriptInterface`, each popping what the
game's method pops, and the small classes it hands out. For `STL13`:

1. **The script's start-up:** 14,183 instructions, no call into the
   game.
2. **`ScriptExtendInterface`:** 98 calls, 475 instructions, and 0x54
   returned. It registers a save callback (+0x530) and a load callback
   (+0x538), makes 67 variables by name (37 `hot_int` with +0x000, 30
   `timer_int` with +0x010, the first `MISSION_SUCCESS`), and takes 29 of
   the game's own from the getters +0x020 to +0x090: the world
   (`character`), `ALWAYS_EVALUATE` (a `dirty_int`), 19 `hot_int`
   (`isCineractiveCancel`, `isCineractiveDone`, `band_selected`, and
   eight each of `moons_team_N` and `tried_warp_team_N`) and eight
   `hot_float` (`strength_team_N`).
3. **The rules' start-up:** 184 calls, 15,247 instructions: for each of
   44 rules, the world's +0x000 gives its rules' engine (`IIIE`), whose
   +0x004 takes the condition, the action and a name (the first
   `FreezeShipsRule`); then 96 subscriptions of a rule to a variable
   (14 to `dirty_int`, 59 to `hot_int`, 23 to `timer_int`). `IIIE`'s
   +0x000 would add a rule whose condition is given a team's value
   (0x41a050) *(from the code)*; no mission calls it, or +0x008, so the
   probe doesn't make them up, and a call to either stops the run.
4. **`ScriptInit`:** its first call into the game is `ScriptInterface`
   +0x1d8 with (1, 0), returning to 0x100035b0, 18 instructions in.
   Answered, it returns after 46 calls and 226 instructions: +0x1d8 for
   (1, 0) to (1, 3), +0x344 for seven object labels (`ship_tuerell`,
   `station_gravenor`, `shipyard`, `ship_wave0_1` to `_4`), and 35 sets
   (`hot_int` +0x01c) of 34 of its variables.

With `-trial`, each of the 44 conditions is called once (2 are true),
each of the 56 actions (making 56 scripts with 77 steps), each step
(making 4 scripts and 4 steps more), then the save and load callbacks,
118 calls to the stream each: 939 calls into the game. Over the whole
run, 117 of the interface's slots are called. Unloaded, the rules'
`DllMain` then the script's take back 44 rules, 96 subscriptions, 67
variables and the 2 callbacks, in 253 calls. Every call came back with
ESP where it was and the x87 stack empty. 1.1 and 1.2 give the same, as
no patch changes a mission.

All 19 pairs, the same in each release:

| Mission | Made (`hot_int`, `timer_int`) | Rules | Subscriptions (`dirty_int`, `hot_int`, `timer_int`) | `ScriptInit`'s first call | Its calls | Conditions true | Save calls | Slots called |
|---|---|---|---|---|---|---|---|---|
| `CoopWave` | 19 (7, 12) | 16 | 26 (8, 5, 13) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(1) | 13 | 1 | 130 | 68 |
| `escort`, `Raider`, `Vanguard` | 10 (6, 4) | 7 | 13 (5, 5, 3) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(1) | 18 | 1 | 30 | 63, 62, 62 |
| `STL12` | 144 (42, 102) | 134 | 179 (36, 49, 94) | `ScriptInterface` +0x344("enterprise") | 89 | 3 | 245 | 127 |
| `STL13` | 67 (37, 30) | 44 | 96 (14, 59, 23) | `ScriptInterface` +0x1d8(1, 0) | 46 | 2 | 118 | 117 |
| `STL14` | 51 (42, 9) | 26 | 58 (20, 31, 7) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(0) | 62 | 7 | 92 | 109 |
| `STL15` | 46 (24, 22) | 48 | 91 (26, 46, 19) | `MISSION_OVER` +0x01c(0) | 58 | 9 | 138 | 122 |
| `STL16` | 45 (19, 26) | 45 | 68 (21, 24, 23) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(0) | 77 | 6 | 148 | 124 |
| `STL21TheSqueeze` | 54 (37, 17) | 34 | 63 (15, 29, 19) | `OPENING_CINERACTIVE_NEEDS_TO_BE_PLAYED` +0x01c(1) | 70 | 5 | 126 | 114 |
| `STL22` | 44 (27, 17) | 49 | 96 (30, 51, 15) | `OPENING_MOVIE` +0x01c(1) | 77 | 3 | 135 | 124 |
| `STL23` | 64 (49, 15) | 27 | 62 (13, 37, 12) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(0) | 81 | 3 | 156 | 130 |
| `STL24` | 76 (49, 27) | 38 | 113 (13, 76, 24) | `NEED_TO_BEGIN_MISSION` +0x01c(0) | 64 | 1 | 129 | 106 |
| `STL25Fulg` | 48 (24, 24) | 45 | 92 (18, 51, 23) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(0) | 78 | 9 | 143 | 126 |
| `STL31` | 63 (20, 43) | 59 | 82 (15, 26, 41) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(0) | 47 | 3 | 120 | 123 |
| `STL32` | 56 (23, 33) | 47 | 83 (10, 42, 31) | `MISSION_SUCCESS` +0x01c(0) | 38 | 2 | 117 | 109 |
| `STL33` | 53 (25, 28) | 49 | 82 (23, 33, 26) | `MISSION_OVER` +0x01c(0) | 58 | 5 | 127 | 107 |
| `STL34` | 50 (25, 25) | 42 | 73 (21, 36, 16) | `WE_NEED_TO_BEGIN_MISSION` +0x01c(0) | 47 | 5 | 170 | 111 |
| `STL35` | 73 (35, 38) | 49 | 119 (14, 73, 32) | `NEED_TO_BEGIN_MISSION` +0x01c(0) | 42 | 1 | 221 | 126 |
| **All 19** | **983 (503, 480)** | **773** | **1,422 (312, 683, 427)** | | **1,001** | **68** | **2,405** | **206 different** |

- Each pair takes the same 29 of the game's objects (551 in all) and
  registers 2 callbacks. A `hot_int` first called is a set (+0x01c) of a
  variable the script made.
- The trial over all 19: 773 conditions and 825 actions called, the
  actions making 824 scripts and 1,185 steps, and the steps run 34
  scripts and 50 steps more: 858 scripts from 857 places in the code and
  1,235 steps from 1,223. The extra script and 12 steps are `STL25Fulg`'s
  `WORLD_BringDownShield`, a script of 12 steps made twice, by an action
  and by a step (`STL25FulgS.dsl` 0x100076d1 to 0x10007757). The
  research's counts of those places in the code
  ([missions.md](../research/missions.md#the-mission-dlls)) are 850 and
  1,225: one run reaches some the count missed and misses some branches
  it found.
- The interface: the 19 call 225 of its 420 slots, of which 206 were
  reached in the trial. +0x240 (`STL16S.dsl` 0x10007dac) is one the
  counts of the code missed, as the interface is put in ECX before a
  jump to the call *(inferred)*. The 19 slots the code calls that the
  trial didn't reach are +0x118, +0x128, +0x15c, +0x1c0, +0x204,
  +0x20c, +0x250, +0x280, +0x35c, +0x3b0, +0x3b4, +0x3c8, +0x3d0,
  +0x3d8, +0x514, +0x594, +0x5d8, +0x64c and +0x664.
- **What each slot pops** is read from the `ret` ending each method in
  `ScriptInterfaceImp`'s table (0x6ab314; 1.1 0x6a9304, 1.2 0x6a930c),
  the same in all three releases: 418 of the 420 *(from the code)*. The
  run bears them out for the slots it reached, each call leaving ESP
  where it was. +0x2f0 and +0x2fc jump on through another object's table
  (0x408f08, 0x408f98), so it isn't known; no mission calls either
  *(from the code)*. 25 slots leave their
  result on the x87 stack, of which the missions call 11 (+0x094,
  +0x134, +0x138, +0x168 to +0x178, +0x180, +0x3c8, +0x5e8); +0x334 and
  +0x338 are cdecl with `this` on the stack and a format and its
  arguments (0x408c90, 0x408d50); +0x3b0 returns a `Vector3` in the
  caller's buffer (`ret 8`, 0x409070) *(from the code)*. How these were
  checked is in
  [REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods).
- **The C runtime's start-up** in the 38 DLLs (each links its own) runs
  with nothing missing, given host threads (its TLS calls) and Windows
  XP's calls (`GetSystemTimeAsFileTime`), as the probe asks for both.

### Running it, by a script

`reluva-tool stlegacy run` plays the program by the host's clock (the
start's probe, `-fixed-clock`, keeps it on its instruction clock), with
no window, its input from a script of steps
([windows.md](../../../common/x86/windows.md#input-by-a-script)), and
reports how far it got and how fast: the frames, draws and instructions
a second over each window of the host's seconds, and the share of the
time in the program's own code, in the stand-ins and waiting, sampled
([cpu.md](../../../common/x86/cpu.md#where-the-time-goes)). What it
needed and what the program does there, *(from the code)* where an
address is given, else *(confirmed)* by running:

- **The movies are paced, the menu isn't.** The movie thread draws a
  frame (0x45bec0) and then sleeps 16 ms (0x5f2fd8), so the logo movies
  play at about 54 frames a second by any clock, 83% of the time
  waiting. The menu calls no wait: by the host's clock it is drawn about
  600 times a second, waiting under 1% of the time, timed by
  `QueryPerformanceCounter` (0x653469, 0x653474) alone.
- **`intro.bik` behind the menu** is the main menu's own:
  `ui\mainmenu.xml` has it twice, a hidden movie playing and the attract
  screen's, both looping, so it's opened again each time it ends (60.8
  seconds, 1,821 frames at 29.97). It costs about a tenth of the menu's
  time, in `BinkCopyToBuffer`.
- **Esc skips a logo movie** once it has drawn a few frames; one sent
  sooner is missed. The script waits for each movie's file and ten
  frames before its Esc.
- **The pointer** is read by the mouse class (its table at 0x6c35b8):
  `GetCursorPos` and `ScreenToClient` (0x4cd61b, 0x4cd627), a point
  outside the window's client area dropped (0x4cd379), then scaled to the
  back buffer's size (0x4cd2b0); its buttons from `PeekMessageA` of the
  mouse's messages alone (0x4cd3d5). The device's window is made 648 by
  507, and the device is full screen at 1024 by 768, so clicks landed
  only once the [Direct3D 9](../../../common/x86/direct3d9.md) stand-in
  moved the window over the display, as Direct3D does without
  `NOWINDOWCHANGES`; the program's flags are 0x46.
- **Its C runtime's `FILE`** is read directly: the number at +16 for
  `_filelength` (0x6280df), loading the campaign's files. Reluva's
  MSVCR71 now keeps it there
  ([windows.md](../../../common/x86/windows.md#visual-c-nets-runtimes-msvcr70-and-msvcr71)).
- **Where to click** is from the interface's files, laid out in 1600 by
  1200 whatever the display (`size 1600x1200` in the script). A region's
  `x` and `y` are from its parent's left or top (`min`), centre
  (`center`), or far edge (`max`: the parent's size less `y` is the
  region's top, *(inferred)*: a click at the other reading did nothing);
  `uDef="max"` sizes it to the parent's far edge less `u`; a template's
  region is its own unless the button gives one. So:
  - the main menu's buttons (`MainMenuOptions`, 280 wide at the centre
    less 140 and 80, each 80 high from `MenuButtonMed`) have their
    middles at 800 across and 560 (Campaign), 640 (Skirmish), 720, 800,
    880 and 960 down;
  - Campaign shows `CampaignSelection`, whose Start Campaign button is
    its list's first, in the same place, 800,560; it loads
    `campaign\Legacy\Legacy.xml`, `sol\STL12.sol`, the mission's pair and
    its HUD;
  - Skirmish sets the transport `LocalInstantAction` and the loop
    `MissionSetup`, which makes the `MultiplayerConnection` loop with its
    local flag (0x60c494, 0x5ff180), reading `ui\xBoxMultiplayer.xml`;
    its match settings' Create Game button is at 1200,1020; then the
    map chosen, and `ui\multiplayer.xml`'s player list, whose Launch
    button is at 1325,1020.
  - The match settings are scroll lists, a row 60 high each from 259
    down (game type, map, number of players, ...), with arrows 100 wide
    at 539 and 1239 across: the map's right arrow is at 1289,349, the
    players' at 1289,410, as `-draws` showed *(confirmed)*.
  - The player list has a row 70 high for each player the map takes,
    the player's own at the top (375), each AI's slot a pull-down at 100
    to 600 across. Opened, it shows four tabs 50 high from 70 below the
    row's top: empty, then easy, medium and hard AI. So slot 2's
    pull-down is at 350,480 and its hard AI at 350,690; slots 3 and 4 are
    70 and 140 lower, as `-draws` showed, the pull-down's tabs drawn and
    then each slot's label changed *(confirmed)*. `reverse="true"` has the
    list draw its rows last first, the player's last *(seen, not traced)*.
- **No map takes eight fleets.** The skirmish lists the maps whose game
  type has the mode's bit (0x6024e1: 2 for deathmatch, 0x10 for co-op
  wave, 8 for escort, 4 for a mode the skirmish screen doesn't offer,
  0x1e for all), and fills the number of players with 2 up to the map's
  own count (0x6027b8, 0x601dce), which the player list then has rows
  for. A map gives both after its nine start slots' records (as
  [the map reader](../formats/sol.md) reads every map): its game type,
  its number of players and an identity (`MPDGameType`, `MPNumPlayers`
  and `MPMapID`, as the setup's writer names them at 0x5ae751)
  *(from the code)*. Every `dm` and `pc` map, and every co-op wave map,
  says 4; only `mpcastor` and `mpkantare`, escort maps, say 7, and the
  skirmish screen offers only deathmatch and co-op wave
  ([missions.md](../research/missions.md#maps)) *(confirmed)*. So the
  busiest skirmish is four fleets.
- **The busiest map** of the deathmatch list, all of whose maps take
  four, is `pccestus.sol`, with the most objects at the start: 240 (167
  asteroids, 48 ice asteroids, 16 nebulae, 4 moons, 2 planets, a
  Federation structure and 2 lights), against `dmterix`'s 237 and
  `dmajilon`'s 221, by their labels *(confirmed)*. No map of the list
  has ships at the start: they are the fleets'.
- **The map list's order** isn't the same from run to run by the host's
  clock *(confirmed: the same clicks of the arrow gave different maps by
  the host's clock, and the same one each time on the instruction
  clock)*; why isn't traced. So
  `data/runs/skirmish.txt` is played with `-host-clock-at playing`: on
  the instruction clock, the same each time, up to the skirmish's start,
  then by the host's. Its eight clicks reach `pccestus.sol` on each
  release, which its `file` step checks.

What it measured (December 2026, 1.0, Reluva's Release build with the
JIT on a four-core 2.30 GHz Xeon with 15 GB, on the recording device, so
nothing drawn; one run each, by the host's clock, so not repeatable to
the frame):

| Where | Frames a second | Draws a frame | Own code | Stand-ins | Waiting |
|---|---|---|---|---|---|
| Logo movies | 54 | 10 | 1% | 13 to 16% (`BinkCopyToBuffer` 10%) | 83% |
| Main menu | 580 to 630 | 25 to 32 | 55 to 63% | 36 to 44% (`__RTDynamicCast` 9 to 10%) | under 1% |
| STL12, its first 100 seconds | 44 to 186, 5-second windows | 118 to 643 | 74 to 78% | 21 to 26% (`SetRenderState` 5%, `ID3DXEffect::SetValue` 4 to 5%) | 0.2% |
| Skirmish, `dmajilon.sol`, the player's fleet, its first 50 seconds | 56, 44, 37, 22, 22, 10-second windows | 268 to 860 | 74 to 79% | 20 to 26% | 0.2% |

The interpreter ran 300 to 460 million instructions a second in the
missions, so a frame of 860 draws took about 18 million: the time is the
program's own, about 21,000 instructions a draw, not the stand-ins'.
STL12's first 100 seconds are its opening scene (its voice lines play)
and the frame rate falls as the draws rise; the skirmish's fall from 56 to 22
as its draws grow from 268 to 860, which ships or effects those are
isn't traced. No call went unbound on any of these routes.

The busiest skirmish, four fleets on `pccestus.sol`
(`data/runs/skirmish.txt` with `-host-clock-at playing -window 10
-seconds 1200`, its last wait made 300 seconds), measured later
(December 2026, Reluva's Release build with the JIT on a four-core 2.60
GHz Xeon with 15 GB, as `lscpu` names it; the recording device; four
runs, two on 1.0). Each ran from the skirmish's start until the
player's fleet was destroyed and the Admiral's Log came up, the AI
being left to fight it; the windows are 10 seconds of the host's, the
battle's alone:

| Release, run | The battle | Frames a second: mean, least, most | Windows under 30 | Draws a frame | Own code | Stand-ins | Instructions a second |
|---|---|---|---|---|---|---|---|
| 1.0, first | 210 s | 26.4, 17.9, 37.7 | 16 of 21 | 112 to 339 | 77 to 86% | 13 to 22% | 155 to 238 million |
| 1.0, second | 140 s | 35.5, 25.7, 51.7 | 6 of 14 | 127 to 318 | 76 to 86% | 14 to 23% | 216 to 255 million |
| 1.1 | 120 s | 31.1, 14.5, 44.8 | 7 of 12 | 128 to 544 | 78 to 87% | 12 to 21% | 209 to 294 million |
| 1.2 | 230 s | 31.4, 19.0, 42.3 | 11 of 23 | 120 to 453 | 74 to 88% | 12 to 26% | 167 to 284 million |

Waiting was under 1% throughout. Each run loaded the same 13 ships'
models, 7 of the Federation's and 6 of the Klingons', and the
captains' voices of both; each began at 38 to 52 frames a second and
fell as the fleets met, the frame rate least where the draws were most
(ships breaking up, *(inferred)* from the debris models loaded then).
The frames took 4.5 to 10 million instructions each, about 30,000 to 70,000 a draw, so here
too the time is the program's own, and its own frames cost more than
their draws do: a frame of 140 draws ran at 36 frames a second with the
interpreter at 162 to 174 million instructions a second. The same
battle went differently in each run, as the host's clock does, and the
host's speed varied as much: the second run on 1.0 ran about a fifth
more instructions a second than the first. Once the Admiral's Log was
up, 41 draws a frame, the program drew 250 to 380 frames a second. No
call went unbound.

The game-files test's `run` step plays `tests/engines/stlegacy/data/runs/stl12.txt`
on the instruction clock: the movies skipped, the campaign begun, STL12
loaded and played 20 of the program's seconds, about 2.4 billion
instructions, in 8 or 9 seconds of the host's; the same each time. Its
`skirmish` step plays `data/runs/skirmish.txt` the same way to 9 billion
instructions: the skirmish set up, launched and its first moments
played, in 43 to 46 seconds of the host's on each release, the same
each time.

`-draws` is how the places above were found: for each of the script's
marks it writes the next frame's draws to a text file of its own, the
interface's in its 1600 by 1200 with their colours, and the effect's pass
of each. The interface's draws are from memory, four vertices each, a
position in clip space first, placed in the viewport set; its text is
drawn from vertex buffers, so only its primitives' count is given
*(seen, not traced)*, two a letter *(inferred)*, which was how
the slots' labels were seen to change.

### Tracing the missions' interface

`stlegacy run -interface <file>` writes what the missions ask of the
program's interface: each pass of their rules (0x419380 in 1.0,
0x4194c0 in 1.1, 0x419780 in 1.2) with its game seconds, the game's
variables before each pass, the objects at the first, and every call
from a mission's DLL into the interface's table by its slot, with its
arguments and the answer. It turns the JIT off, as it watches every
block's transfer, so a run is slower. `tests/engines/stlegacy/data/runs/stl12-trace.txt`
begins as `stl12.txt`, then turns the options' tutorial off (its
dialogs pause the game until answered, and no key or click tried
answers them), closes the objectives' screen the mission opens as it
starts, which holds the passes, and plays on: the camera turned by
the pointer, F to fly to the planet, F held and the context menu's Scan
clicked, then the camera on to the iceteroid, F and Q, to the ambush
([native-game.md](native-game.md#stl12-in-the-trace)). Its eight
minutes of the game's clock take about three of the host's. Its `hold`
and `release` keep a key down across the steps between, as the context
menu wants ([Input by a script](../../../common/x86/windows.md#input-by-a-script)).
`-passes n` ends the run after that many passes. The format, and how
`stlegacy play -compare` holds the native game against it, are in
[native-game.md](native-game.md#the-interfaces-trace).

```bash
reluva-tool stlegacy run <game folder> -save <folder> -fixed-clock \
    -script tests/engines/stlegacy/data/runs/stl12-trace.txt -interface hosted.txt
reluva-tool stlegacy play <game folder> -compare hosted.txt -interface native.txt
```

The trace holds the mission's labels and file names: it stays with the
copy it was made from, and the game-files test's `trace` step keeps
only its counts and checksums.

### What this sizes

- **Way B, the program hosted:** nothing it imports is left unbound,
  with MSVCP71, the Windows and C runtime calls, Bink, D3DX9 and Direct3D
  9's recording device; DirectPlay 8 and Voice, for network play, are
  still to come. On them the program's start reaches its main menu and
  draws it on, at 0.93 million instructions a frame; on a four-core 2.30
  GHz Xeon, with the JIT, the interpreter runs 145 to 194 million
  instructions a second, so about 200 menu frames a second, before any
  drawing ([PLAN.md](../PLAN.md#phases), the gate's first measurement)
  on one machine *(confirmed)*. By the host's clock, `stlegacy run`
  measures the menu at about 600 frames a second, STL12's opening at 44
  or more, a skirmish of one fleet falling to 22, and the busiest
  skirmish, four fleets in battle, at 26 to 36 frames a second on the
  mean of each run, 15 to 52 over 10 seconds
  ([Running it, by a script](#running-it-by-a-script)).
- **Way A, a native engine:** the missions run in the interpreter as
  they are, against a `ScriptInterface` of Reluva's: all 19 pairs load,
  agree on the version, register their 773 rules and run their start and
  one call of every condition, action and step without a fault. How
  each of the 225 slots they call is called is known; what each does for
  the game is still to be worked out. The made-up
  game answers with nothing of the game's (no ships, no positions), which
  a native engine would have to supply.
- **Either way,** the mission side is the same work, as way B's program
  hosts the same DLLs.

## In Reluva

Not played yet; these are probes, as `reluva-tool stlegacy` commands:

- **`host/game_process.{h,cpp}`:** `GameProcess`, the program and its
  network library in the x86 interpreter with the process set up as
  [Loading and starting the program](#loading-and-starting-the-program)
  says: Reluva's MSVCR71 and MSVCP71, the era's GDI, DirectInput 8,
  Winsock with no network, Windows XP's calls and host threads,
  [Direct3D 9](../../../common/x86/direct3d9.md)'s recording device, on
  a desktop of 1024 × 768 in 32 bits, [D3DX9](../../../common/x86/d3dx9.md)
  27, its effects told of on that device, and
  [Bink](../../../common/x86/bink.md), silent; a save
  folder outside the game's, which it refuses to start without;
  `Options::ownDlls` for the game's own runtimes in place of Reluva's,
  each loaded after those it imports from (Reluva's MSVCP71 after the
  game's `msvcr71.dll`, if that's given).
- **`host/start_probe.{h,cpp}`:** `probeStart`, which runs the start
  until the first call nothing stands in for, a fault, an exit or a
  limit, and reports what was asked for on the way, and what Direct3D 9
  and D3DX9 were given: the frames presented, the first and the last,
  their draws and effects' passes, what was made; the instructions it
  counts are those that ran, not the one a limit stopped at.
  `reluva-tool stlegacy start <game folder>` runs it (`-imports`, `-own`,
  `-save`, `-limit`, `-seconds`, `-calls`, `-log`;
  [REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-tools)), and
  `reluva-tool stlegacy run <game folder>` by the host's clock, with
  input from a script, the speed and the profile (`-input`, `-script`,
  `-seconds`, `-limit`, `-window`, `-fixed-clock`, `-host-clock-at`,
  `-no-profile`, `-full`, `-files`, `-draws`, `-log`, `-calls`; [Running
  it, by a script](#running-it-by-a-script)), and `-interface` and
  `-passes` ([Tracing the missions'
  interface](#tracing-the-missions-interface)), through
  `StartOptions::watch`.
- **`host/interface_trace.{h,cpp}`:** `HostedInterfaceTrace`, the
  missions' calls into the interface and their passes, told from the
  interpreter's transfers; the format is
  `missions/interface_trace.{h,cpp}`'s, shared with the native game. `Options::hostClock` leaves
  the process on the host's clock; `GameProcess::hostClockFromNow` moves
  it there at a moment, its milliseconds carrying on, the date left
  fixed, and `StartOptions::hostClockAt` at a script's mark, from which
  the speed lines begin again; `describeDraws` tells a frame's draws, as
  `-draws` writes them.
- **`missions/script_interface.{h,cpp}`:** the interface's table as
  `Legacy.exe` has it: what each slot pops, the x87 and variadic slots,
  the getters, the small classes' tables.
- **`missions/fake_game.{h,cpp}`:** `FakeGame`, the game's objects made
  up, as tables of 467 thiscall natives that pop what the game's methods
  pop: variables, rules and subscriptions, scripts and steps, the
  callbacks, answering every other call with 0.
- **`missions/mission_probe.{h,cpp}`:** `probeMission`, a pair loaded as
  [The missions' interface](#the-missions-interface) says, each call
  into the DLLs made through a stub that checks ESP and the x87 stack.
  `reluva-tool stlegacy mission <game folder> [mission|all]` runs it
  (`-calls`, `-trial`, `-unload`, `-log`, `-quiet`).
- `reluva-tool media-needs <file> -unbound` is shared
  ([media-libraries.md](../../../common/x86/media-libraries.md)).

## Sources and checks

- **Where the facts come from:** the probes' output on the English 1.0
  install and on folders of 1.1 and 1.2 (the install with each patch's
  files laid over it: [game-files.md](game-files.md)), and `Legacy.exe`
  1.0's code for what the probes copy (the loading order, the slots'
  pops), by a linear disassembly
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md)), and its code
  at each call the shared stand-ins were added for, for what it does with
  the answer (`reluva-tool pe-disasm`); the COM calls the program made
  of Direct3D 9 and D3DX9, logged with their callers in a build of the
  probe's own, for [Direct3D 9](#direct3d-9) and the effects' methods.
- **How it was checked:** each probe run on the three releases, its
  output compared between them; the game's folders checked unchanged
  after each run (`find -newer`); `reluva-tool media-needs -unbound`
  against `reluva-tool stlegacy start -imports`, which load the files
  apart and agree; the mission probe's
  counts against the research's, by mission; the game-files test's
  `start`, `run` and `missions` steps and the unit suites
  `stlegacy.unit.start` and `stlegacy.unit.missions`
  ([TESTING.md](../TESTING.md)).

## Open questions

- What +0x2f0 and +0x2fc pop, and what each of the 225 slots the
  missions call does in the game.
- What the program's device acceptance callback (called at 0x66d1ec)
  checks of the caps, and what a card without shader model 3 would get.
- What the four threads started at 0x61e9f0, and the one at 0x4cc870,
  are for: the plan's five are movies, input, the campaign list, a
  scheduler and streamed sound *(inferred)*; 0x45b410 is the movie
  thread, and which the others are isn't traced.
- How fast the hosted program runs with the renderer drawing, the rest
  of the gate's second question ([PLAN.md](../PLAN.md#the-gate)); what
  grows the skirmish's draws from 268 to 860 a frame; and what in the
  program's own code a skirmish's frame spends its 4.5 to 10 million
  instructions on.
- Why the skirmish's map list is in another order from run to run by the
  host's clock; and whether a skirmish of more than four fleets can be
  set up at all, as no map the skirmish lists takes more.

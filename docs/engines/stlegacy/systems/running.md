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
| d3dx9_27 | 23 | | 12, those that need a Direct3D 9 device ([below](#d3dx9s-23)) |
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
| **All** | **504 (500)** | **167 (156)** | **12 in each release, each a different function** |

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
  and nothing stands in for it, so that fails (`LoadLibraryW`, 0x66c2c4)
  and the start ends there ([below](#loading-and-starting-the-program))
  *(confirmed)*. `AVIFIL32.dll` and `IMM32.dll` are names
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
  MSVCR71 lacks 17; `d3dx9_27.dll` 32 of its 166 imports have nothing
  (12 of GDI32's, 19 of msvcrt's, one of KERNEL32's), and it holds the
  IDs of Direct3D 9's texture and volume texture; `binkw32.dll`'s 122 all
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

Direct3D 9 and D3DX9 are for the plan's phases 4 and 7, DirectPlay 8 and
Voice for its phase 10 ([PLAN.md](../PLAN.md#phases)).

### D3DX9's 23

Where 1.0 calls each, through its thunks at 0x67eb9c to 0x67ec20
(`reluva-tool pe-disasm`; *from the code*), and whether it needs a
device. 11 need none, and Reluva's
[D3DX9](../../../common/x86/d3dx9.md) has them; the 12 others take an
`IDirect3DDevice9` or make, fill or read its textures, so they wait for
Direct3D 9's stand-in, which they would draw on:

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
([graphics.md](../research/graphics.md#textures)) *(inferred)*.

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
*(confirmed)*. None is played in the start yet: the intros come after
Direct3D 9 is made ([sound-and-movies.md](../research/sound-and-movies.md#bink)).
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

Then, with D3DX9 and Bink stood in for *(confirmed)*:

- `D3DXCheckVersion(32, 27)`, the Direct3D and D3DX versions it was built
  for (0x659b84), is TRUE; were it not, the program would report
  "Incorrect version of Direct3D and/or D3DX." (0x6ed0e8) *(from the
  code)*;
- it loads `d3d9.dll` from the system folder (`LoadLibraryW`, 0x66c2c4,
  from 0x66c250, by way of 0x66c3a0; 1.1 0x66a714, 1.2 0x66a814), which
  isn't there, so it asks for none of its functions and has no
  `Direct3DCreate9`; 0x659c49 then returns 0x80040901 *(from the code)*;
- the graphics engine's start (0x56f1b0) fails, and it logs "Could not
  start Mad3D graphics engine." (0x6b5b40) and shows a message box
  (`MessageBoxA`, 0x479c2f) of its string
  `UI_GRAPHICS_STARTUP_ERROR_MESSAGE`, "Graphics initialization failed.
  No compatible Direct3D8 hardware accelerator detected.", captioned
  with the untranslated key `UI_INITIALIZATION_ERROR_TITLE`;
- it writes `shell.set` in `My Documents\STLSave` (66 bytes, all zero)
  and calls `exit(0)`.

It ends there after 83,068,061 instructions and 2,925,955 stand-in calls
(1.1 82,190,593 and 2,897,361; 1.2 82,241,103 and 2,901,069), the same
in three runs of 1.0, though which stand-ins were called last differs
between them, as the program's threads take turns differently. No movie has been opened, and no D3DX9 call but the
version check made.

Before D3DX9 was stood in for, the start stopped at `D3DXCheckVersion`,
after 82,152,966 instructions (1.1 81,275,498; 1.2 81,325,958).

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
  files in the same order as on Reluva's runtimes, and shows the same
  message box. The game's own `exit` then runs on, and the program faults
  at 0x66d684 (1.1 0x66ba94, 1.2 0x66bbd4), reading +0x58 of a null
  object, after 145,137,700 instructions (1.1 140,367,424; 1.2
  140,518,141): one of the program's static destructors on an object the
  failed graphics start never made *(inferred)*. Reluva's `exit` ends the
  process at once, so this isn't reached on its runtimes. Before D3DX9's
  stand-in, this run stopped at `D3DXCheckVersion`, after 144,180,151
  instructions (1.1 139,409,875; 1.2 139,560,542).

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

### What this sizes

- **Way B, the program hosted:** what it calls that nothing stands in for
  is 12 imports in each release, D3DX9's that need a device, with
  MSVCP71, the Windows and C runtime calls, Bink and D3DX9's others done.
  Beside them, Direct3D 9, loaded by name, and DirectPlay 8 and Voice
  for network play. On Reluva's runtimes the program's start gets
  through its splash window, reading its settings, `db.pak` and its
  string tables, starting two threads and D3DX9's version check, to
  loading `d3d9.dll`, which isn't there, and ends. How fast it runs, the gate's question, isn't
  measured: nothing has been drawn yet.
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
  [D3DX9](../../../common/x86/d3dx9.md) 27's functions that need no
  device, and [Bink](../../../common/x86/bink.md), silent; a save
  folder outside the game's, which it refuses to start without;
  `Options::ownDlls` for the game's own runtimes in place of Reluva's,
  each loaded after those it imports from (Reluva's MSVCP71 after the
  game's `msvcr71.dll`, if that's given).
- **`host/start_probe.{h,cpp}`:** `probeStart`, which runs the start
  until the first call nothing stands in for, a fault, an exit or a
  limit, and reports what was asked for on the way; the instructions it
  counts are those that ran, not the one a limit stopped at.
  `reluva-tool stlegacy start <game folder>` runs it (`-imports`, `-own`,
  `-save`, `-limit`, `-seconds`, `-calls`, `-log`;
  [REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-tools)).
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
  the answer (`reluva-tool pe-disasm`).
- **How it was checked:** each probe run on the three releases, its
  output compared between them; the game's folders checked unchanged
  after each run (`find -newer`); `reluva-tool media-needs -unbound`
  against `reluva-tool stlegacy start -imports`, which load the files
  apart and agree; the mission probe's
  counts against the research's, by mission; the game-files test's
  `start` and `missions` steps and the unit suites
  `stlegacy.unit.start` and `stlegacy.unit.missions`
  ([TESTING.md](../TESTING.md)).

## Open questions

- What +0x2f0 and +0x2fc pop, and what each of the 225 slots the
  missions call does in the game.
- What the program does once `d3d9.dll` loads: a Direct3D 9 device that
  records what it's asked to draw, and D3DX9's 12 that need it, come
  next ([PLAN.md](../PLAN.md#phases)).
- What the two threads started at 0x61e9f0 are for: the plan's five are
  movies, input, the campaign list, a scheduler and streamed sound
  *(inferred)*, and which of them these are isn't traced.
- How fast the hosted program runs, the gate's question
  ([PLAN.md](../PLAN.md#the-gate)).

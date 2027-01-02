# James Bond 007: Nightfire: the hosted game

> **Status:** partial · **Code:** `src/engines/nightfire/host/` · **Checked against:** the game's plain modules, the demo's plain launcher, and a retail 1.0 install run in Reluva's emulator · **Confidence:** what the modules expect of their caller from the code; the launcher's part from the demo's launcher's code, or inferred, as marked

## Overview

Reluva runs the game's own DLLs in its x86 emulator and does what the
game's launcher, `Bond.exe`, would do, without running it
([PLAN.md](../PLAN.md#decisions)). This page is that host: what the DLLs
expect of their caller, where everything goes in memory, what the game
sees of files, the registry and the network, and how far it gets. So
far the game's modules all load, the renderer opens its device on
Reluva's Direct3D 8, the engine starts with the player's CD key,
`m1_austria01`'s server is spawned, the local player joins, and the
level is drawn, frame after frame, with no input.

## How it works

### What the launcher does

The retail launcher's own code is encrypted, so what it does is worked
out from what the DLLs expect of their caller: their exports, their
imports and the code that calls them, and from the demo's launcher,
whose code is plain ([research/modules.md](../research/launcher.md)).
The demo is of an earlier engine build, so where the two differ the
retail modules' code wins. In order:

1. **`Platform.dll`** is loaded first: the launcher's import table names
   it, so Windows loads it with the launcher.
2. **Its memory bank** is set up: `MembankInitialize` (0x100010d0, stdcall,
   its result by a hidden pointer) takes a size in bytes, rounded up to
   16, and the name of a report file. It gets the bank's block, the size
   and 32 bytes, from `VirtualAlloc` (0x10002900, 0x1000105c). The name
   isn't kept: the function that takes it only checks the bank was
   started (0x100026d0). Every Gearbox module allocates from the bank, so
   until it's set up each allocation fails with result 0x4303000c, which
   `Platform.dll` reports and stops at a breakpoint (0x100074c0–0x100074e4).
   `Bond.exe`'s readable data names the bank's start and stop, so the
   launcher is taken to do it *(inferred)*. The size it gives isn't known; its
   readable data has `-hunk` and `-heap` switches (0x415bc0, 0x415bc8),
   which may set it and the engine's heap below *(inferred)*.
3. **`RenderD3D.dll`, `GUI.dll` and `engine.dll`** are loaded, and
   their tables got: `Sys_EngineAPI(1, 0xb8, table)` (0x43095640) fills
   the engine's, and `GUI_api(1, 0x14, table)` (0x45014470) the GUI's,
   its version, its size and three functions, Init, Shutdown and the
   menus' manager.
4. **The renderer is opened** (the demo's 0x401890): `CreateRender`
   (0x440102d0), then its features (`CreateRenderFeatures`, 0x44016740,
   which start at 640 by 480, 32 bits, 60 Hz, at 0x44016d00) and its
   platform information (`CreateRenderPlatformInfo`, 0x44020c90), each
   given the renderer. The platform information is told, through its
   table's slots 0x00, 0x04 and 0x0c, what makes the window, what takes
   it down and what is told it became active. The renderer's slot 0x04
   (0x440108a0) is given the platform information and makes Direct3D 8
   (version 220), slot 0x08 (0x440116d0) takes the features and slot
   0x10 (0x44011160) opens the device: it calls the window's maker,
   cdecl, with the platform information's +0x1c, whether full screen,
   and the width and height (0x44010b5c), unless the platform
   information holds a window already at +0x20. Slots 0x04 and 0x10
   return a byte, false on failure; the demo tries again at 640 by 480
   and 16 bits. The retail renderer's table has one slot more at the
   start than the demo's (slot 0x00, 0x44010870, keeps three file
   callbacks for its textures), so each of these is the demo's slot
   plus 4 *(from the code)*. Then the renderer is told how many draw
   lists to keep (the demo's 0x401b36–0x401b4b): see
   [The renderer's draw lists](#the-renderers-draw-lists).
5. **The GUI is started** (the demo's 0x402a70): Init (0x450143e0) takes
   a block of 16 dwords that must start with 1 and 0x40, copies it (to
   0x45030e18), makes the manager, and seeds the C runtime's random
   numbers with the time (0x4501441e–0x4501442b). The block holds the
   renderer, its features, the video textures' maker
   (`CreateRenderVideoTexture`) and eleven of the engine's entries
   ([research/modules.md](../research/modules.md#the-other-interfaces)).
6. **The engine is started:** its start (entry 23, 0x43094c10), then
   the start's second stage (entry 15, 0x43094ee0, no arguments), which
   runs the config scripts. The demo then shows the window, starts the
   menus' intro script, and gives the engine each `+` command of its
   command line as console text (0x402d40), `+map m1_austria01` as
   `map m1_austria01` and a newline, through entry 11 (0x4303d820).
7. **Each frame** (the demo's 0x4037d0–0x4038b0) calls entry 20
   (0x43059090) with the seconds since the last as a float, 1, and
   where it says it's quitting: 4 there, or a result of 3, ends the
   loop.

**The engine's start** takes eight arguments, cdecl, and returns 1:

| Argument | What |
|---|---|
| 1 | The command line: copied, up to 1 KB (to 0x44b7b5c8), and split at blanks into at most 50 words (0x43094d10) |
| 2, 3 | The engine's heap: its address and its size in bytes, which the start keeps for its heap (0x4309a4b0, at 0x44b8073c and 0x44b80744) and prints in megabytes (0x43058586–0x430585a2). The launcher allocates it *(inferred)* |
| 4 | The host block, 0x60 bytes, copied (to 0x44b7af00): 1 and its size, the renderer, its platform information and its features at +0x0c to +0x14, the renderer's makers of materials and viewports, then the launcher's functions ([research/modules.md](../research/modules.md#enginedlls-one-export)) |
| 5 | Where the window's handle is (kept at 0x44b7ace8) |
| 6 | A byte: when set, the master server list's set-up (0x43094dc1) |
| 7 | A byte, handed on to the engine's set-up (0x43094d9e); what for wasn't followed |
| 8 | A folder searched before the install, copied, up to 1 KB (to 0x44b7b9c8); not used when it's empty (0x43040f02) |

The current folder must be the install's: the start takes it as the base
folder (`GetCurrentDirectoryA`, 0x43094c98), dropping a final `/`, and
finds `bond/` below it. Then (0x43058470) it sets up its heap and its
file system (0x43042ac0), which opens `bond/assets.007`, then calls
0x43028110, which makes the first call on the renderer at +0x0c, its
table's slot 0x1c (0x43027e01), which needs the device made. Winsock is
started later in the same start (`WSAStartup` for version 1.1,
0x43068a02, called at 0x43058568), single player or not. The engine
then loads `Audio.dll` by name, after looking for it with
`FindFirstFileA` (`Platform.dll`, 0x100058c0), and `Audio.dll` its
sound filters, the Ogg Vorbis one needing `vorbisfile.dll`,
`vorbis.dll` and `ogg.dll`.

### The renderer's draw lists

`RenderD3D.dll` draws a frame from lists that the engine, the client and
the GUI fill as the frame is worked out, each list drawn in turn with a
viewport of its own. They belong to the renderer's virtual base, whose
table (0x44092ad0) holds *(from the code)*:

| Slot | What |
|---|---|
| 0x00 | How many lists to keep (0x44024160): until it's called, none |
| 0x04 | A list's viewport (0x44024220) |
| 0x08 | A list given something to draw (0x44024240), at most 9,999 a frame; refused, returning false, for a list it doesn't keep |
| 0x0c | The frame (0x440242a0): the device checked (`TestCooperativeLevel`), the target cleared, the scene begun, every list drawn, the scene ended and presented |
| 0x10 | The lists emptied for the next frame (0x440240c0) |

The engine fills list 3 (0x4304a5f6) and the GUI list 5 (0x45010540),
and the engine gives lists 0 to 5 their viewports
(0x430521e4–0x43052259); the client fills list 2 (called from
`client.dll` 0x4101c1b2, *seen running*). Neither the engine nor
the GUI says how many lists there are: the launcher does, once the
device is open, through slot 0x00. The demo's launcher gives 5
(0x401b49). Without the call every draw is refused and each frame is
only cleared, which is what stopped attempt 1
([TESTING.md](../TESTING.md#attempt-2)). The retail launcher's number
is in its encrypted code; Reluva gives 6, the fewest that hold every
list the retail modules use *(inferred)*.

**A single-player game** is a server of the engine's own and its local
player, who connects to it. Before starting one the engine asks the
host block's +0x44 whether to go ahead (0x4305a423, 0x4305ef0b); the
demo's launcher always says yes (0x401000). The local player's
connection carries a certificate made from the CD key that +0x48 gives
(0x430316d0): the key's MD5, as 32 hex digits, or nothing without a key
(0x430317c3). The server refuses an empty certificate, and with its
protocol 2 one not 32 characters long, turning the player away
(0x43084390–0x43084474), the local player too: no exception for the
local player was found there, and running it shows it. The demo's
launcher gives a key of its own (0x401010). So, as in the original,
single player needs the player's own key too
([PLAN.md](../PLAN.md#decisions)).

### The memory layout

The address space is a 32-bit Windows process's own half, 2 GiB; the
emulator's memory costs only the pages used. Every module asks for a
base and has relocations, so any could be moved. As Reluva lays it out,
from the bottom:

| From | To | What |
|---|---|---|
| 0x00010000 | 0x00020000 | The first blocks handed out, while the DLLs start |
| 0x00020000 | 0x08020020 | `Platform.dll`'s memory bank, 128 MiB and its header, from `VirtualAlloc` |
| 0x08020020 | | The process's heaps and pages (`HeapAlloc`, `VirtualAlloc`, threads' stacks): the first room there is, from the bottom |
| 0x10000000 | 0x100f8000 | `Platform.dll`, at its own base |
| 0x10100000 | 0x10125000 | `Containers.dll`, moved |
| 0x10130000 | 0x1014f000 | `zlib.dll`, moved |
| 0x10150000 | 0x10173000 | `Streams.dll`, moved; the DLLs the engine loads later that ask for 0x10000000 (the sound and Vorbis DLLs) go after it |
| 0x20000000 | 0x24000000 | The engine's heap, 64 MiB |
| 0x41000000, 0x42000000 | | `client.dll`'s and `game.dll`'s own bases, for when the engine loads them |
| 0x43000000 | 0x44baa000 | `engine.dll`, at its own base: 27.7 MiB, almost all a zero-filled `.data` |
| 0x44bb0000 | 0x44c59000 | `RenderD3D.dll`, moved: it asks for 0x44000000, inside `engine.dll` |
| 0x45000000 | 0x4503a000 | `GUI.dll`, at its own base |
| 0x7fbce000 | 0x7ffd0000 | The main thread's information blocks and its 4 MiB stack |
| 0x7ffe0000 | 0x80000000 | The emulator's native functions, in about the top 64 KiB |

The reasons:

- **`engine.dll` keeps its base.** Its image covers `RenderD3D.dll`'s
  base, so one of them moves. The launcher loads the renderer first
  *(inferred)*, so on Windows `engine.dll` would be the one moved; Reluva
  keeps its place free for it while the others load, as the engine is
  the module most studied, and every address of it in these pages is
  where it runs.
- **A DLL whose base is taken goes in the first room above it,** in
  64 KB steps: so the DLLs that share 0x10000000 follow each other there,
  as they are loaded, and `RenderD3D.dll` follows `engine.dll`'s image.
  Each stays near its own addresses, and the bottom of memory stays
  whole for the heaps.
- **The main thread's stack at the top,** below the native functions, so
  nothing low is taken by it.
- **The engine's heap at 0x20000000,** a place of its own between the
  DLLs that share 0x10000000 and `client.dll`'s base, with room for 512
  MiB. Its size and the bank's are Reluva's choice
  ([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)).
- **The memory bank** is wherever `VirtualAlloc` finds room, as on
  Windows: the first room from the bottom.

## In Reluva

- **The host:** `GameHost` (`src/engines/nightfire/host/game_host.cpp`)
  makes the process: 2 GiB, the install as drive C and the current
  folder (`C:\`), the program named `Bond.exe` there, its threads on host
  threads, the C runtime, the media libraries with Direct3D 8 and a
  DirectSound 8 that's silent unless asked otherwise, Winsock and Windows XP's calls. It maps the
  launcher's modules (`launcherModules()`,
  `src/engines/nightfire/host/layout.cpp`) where
  [The memory layout](#the-memory-layout) puts them, then on the main
  thread runs each DllMain, the memory bank set up after `Platform.dll`'s,
  and then does what the demo's launcher does, in its order: the engine's
  and the GUI's tables, the renderer opened and given its draw lists, the
  GUI started, the engine started, the map's console command, and the
  frames. There's no EXE (`Win32Process::runWithoutExe`).
- **The CD key** is the player's own, entered once in Reluva's settings
  (Game Settings, *CD Key*: `GameOption::secret`, typed in hidden, never
  shown, and left out of diagnostic reports), and given to the engine at
  every start through the host block's +0x48. Without one the game isn't
  started, and the player is told why (`kNoCdKey`); Reluva doesn't judge
  whether a key is valid. It's never logged. The tests and the
  game-files steps give an obviously made-up one
  ([PLAN.md](../PLAN.md#decisions)).
- **The window** is Reluva's: a popup the size of the picture, with
  Windows' default window procedure. Nothing is sent to it, so there's
  no input. Direct3D 8 is the emulator's stand-in, drawing in memory,
  so a run is the same each time.
- **The host block's functions,** as far as the run reaches them: the
  device's check each frame and the end of its counts are the
  renderer's own (its virtual base's slots 0x0c and 0x10, 0x440242a0
  and 0x440240c0), as the demo passes them on (0x4017f0, 0x401810);
  those the demo does nothing in do nothing; a game's launch is always
  let go ahead; a movie is skipped, as if it had ended; the CD key is
  the player's. The menus' manager is GUI.dll's.
- **For the gate** ([PLAN.md](../PLAN.md#the-gate)), asked for in
  `GameHost::Options` and off unless asked: Direct3D 8's capability
  profile and draw threads; each `Present` showing the frame before
  (`DirectX::presentLate`, as a player would have it: the game works out
  the next frame while the draw threads draw this one), which the tool
  has on the wall clock and off on the instruction clock, whose frames
  the checksums and the `level` step record; native code for the x86
  blocks off; the
  sound card's output mixed as it plays and taken every 10 ms at real
  time, as a device would take it, with nothing heard, its underruns
  counted; and what's measured (`GameHost::snapshot()`): the
  processor's time split, Direct3D's draws and refusals
  ([directx.md](../../../common/x86/directx.md)), the sound's mixing and
  underruns, and the moment of the map's command, for the load. The
  display's size goes to the engine through the registry, as Reluva's
  settings would. `reluva-tool nightfire host` gives them its options
  ([TESTING.md](../TESTING.md#how-to-run-the-gate)).
- **The music** (`VorbisFile`, `src/engines/nightfire/host/vorbis_file.cpp`)
  is decoded by Reluva's stb_vorbis on the wall clock, in place of
  `vorbisfile.dll` and the `vorbis.dll` and `ogg.dll` it imports, which
  then aren't loaded (`GameHost::Options::nativeVorbis`; the tool's
  `-vorbis native|emulated`, native unless on the instruction clock;
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice) for how the
  samples differ). Only `AudioFilterogg.dll` imports `vorbisfile.dll`,
  and only three of its calls, which are what's stood in for:
  - `ov_open_callbacks`, at 0x1000124b, with the filter's own callbacks
    and its file object's +0x18 as the stream's state: the whole stream
    is read through the read callback (0x10001000) and opened; the
    filter then reads the stream's `vorbis_info` through the state's
    +0x48, its channels at +4, rate at +8 and nominal bitrate at +0x10,
    which it sizes a buffer by (0x10001266–0x10001277), so that's
    written there as the stream's header says, the state's +0 being the
    datasource, as libvorbisfile's documentation has it *(from the
    code)*. Not Ogg Vorbis, it's -132 (`OV_ENOTVORBIS`);
  - `ov_read`, at 0x10001388, always 16-bit, signed, little-endian,
    into the filter's buffer, until it gives 0 or less; then, if the
    sound is to loop (0x10001394–0x100013a7), the filter goes round by
  - `ov_raw_seek` to 0, at 0x10001346, the only place it's called:
    back to the start. Any other place is refused, -131 (`OV_EINVAL`).

  The filter never calls `ov_clear`, which it doesn't import, so the
  last 8 streams opened are kept and an older one's state is forgotten
  *(inferred)*. The numbers the calls return are libvorbisfile's
  documented ones.
- **The GPU** (`DirectX::DrawThreads::kGpu`,
  [directx.md](../../../common/x86/directx.md#drawing-on-the-gpu)):
  `reluva-tool nightfire host -draw gpu` sets up the SDL backend's GPU
  compute, as LEGO Island's and Need for Speed's tools do, and Reluva's
  own program sets it up for every engine, so a Run of the game would
  have it too once it asks for the GPU by a setting of its own (Run
  doesn't host the game yet). Before, the tool didn't, so its GPU runs,
  the reference machine's too, fell back to the draw threads. What the
  GPU draws of Direct3D 8's, from Reluva's code:
  - triangles through a vertex shader, shaded on the draw threads and
    given to the GPU in their turn, the game going on meanwhile;
  - not a draw with a pixel shader, from a cube texture or with a blend
    operation Direct3D 7 hasn't got (`PixelConfig::beyond7`): those are
    drawn on the processor, on the game's thread alone, after what the
    GPU drew into their target and depth buffer is brought back, where
    without the GPU they'd be on the draw threads;
  - not points or lines, nor a target other than 16-bit 565 or 32-bit
    888, nor a depth buffer other than 2 or 4 bytes a pixel.

  The container has no GPU; a software Vulkan device (Mesa's lavapipe,
  which draws on the processor) ran the same, with the same frames on
  the instruction clock, but says nothing of a GPU's speed
  ([TESTING.md](../TESTING.md#the-gates-measurements-in-a-container-round-2)).
  **Untested on a real GPU.**
- **What it doesn't give yet** stops the run, saying what was asked for:
  the rest of the host block's functions, and the renderer's calls back
  when its window ends or becomes active.
- **Files:** the install is drive C's root, and the current folder.
  Everything the game writes goes to the save folder, at the same path
  below it, and is read back from there first; the install isn't
  changed. The per-user folder (`SHGetFolderPathA` for local application
  data) is the emulator's, `C:\WINDOWS\Application Data`, so the
  config, the saves and the menus' settings are to be under the save
  folder's `WINDOWS/Application Data/Gearbox Software/Nightfire/bond/`,
  and the logs and reports the game writes in the install under its
  `bond/` and its top ([game-files.md](game-files.md#where-the-game-writes)).
  Run from the launcher, the save folder is to be the one it keeps for
  each game; Run doesn't host the game yet.
- **The registry** (`seedRegistry`) is seeded from Reluva's settings each
  run, never from the machine it runs on: `region` = `EN` under
  `HKLM\SOFTWARE\GEARBOX\NIGHTFIRE`, and the six display values as
  DWORDs under `HKCU\Software\Gearbox Software\Nightfire`, as the engine
  writes them (0x430a1a92–0x430a1b16): 640 by 480, 32 bits, 60 Hz, no
  multisampling, and vertical sync from Reluva's own setting. What the
  engine writes there isn't kept between runs.
- **Winsock without a network** (`OfflineNetwork`): starting it
  succeeds, sockets are made and bound, a datagram sent is lost and none
  arrives, a connection is refused, and only the machine's own name and
  `localhost` are found, at 127.0.0.1. Nothing reaches a real network.
- **Timing:** on an instruction clock (`-clock`), the time is the
  instructions run, and the date fixed, so a run is the same each time.
- **The command:** `reluva-tool nightfire host <install>` loads and
  starts the game this far, and prints the modules loaded and their
  bases, the engine's heap, the main stack, the memory bank's size,
  where it stopped and why, the datagrams lost, the frames presented and
  the engine's frames, a checksum of the presented frames' pixels, how
  many were of one colour (nothing drawn), and with `-count` the
  instructions run in each module. `-cdkey` gives the CD key (never
  printed), `-map` a map to start, `-frames` the frames to run until
  (none: it stops once started), `-from` a frame to measure from (the
  instructions each frame took from it on, by module, and the frames
  and instructions a second on this machine's clock), `-shots` a folder
  to save each presented frame to as a TGA, `-save` the save folder (a
  temporary one if not), `-args` the engine's command line, `-heap` and
  `-membank` their sizes in MiB, `-clock` the instructions to the
  millisecond, `-limit` a limit on instructions, `-vorbis` how the music
  is decoded, and `-log` logs the files opened and the program's output.
  `reluva-tool nightfire vorbis-compare <install>` decodes the music
  both ways and says how they differ.

**How far it gets.** On a retail 1.0 install every DllMain runs, the
renderer makes its device in a 640 by 480 window, the GUI and the engine
start, and the engine loads `client.dll`, `Audio.dll` and its sound
filters: about 1.17 billion instructions on the instruction clock. With
`-map m1_austria01` the engine spawns the map's server and loads its
world, models, textures and sounds, about 12.8 billion instructions,
most of them `RenderD3D.dll` converting textures and `engine.dll`,
showing its loading screen; the local player joins with the made-up
key at the 41st frame, and from the 59th the level fades in: the castle
in the snow, the player's pistol and the HUD, with no input
([TESTING.md](../TESTING.md#attempt-2)).

## Sources and checks

- **Where the facts come from:** the code of `engine.dll`,
  `Platform.dll`, `RenderD3D.dll` and `GUI.dll` at the addresses given
  (at their own bases), and their exports and imports; of the retail
  `Bond.exe`, only its import table and the readable strings of its
  `.rdata`; and the code of the demo's own `Bond.exe`, which isn't
  protected, at its addresses.
- **How it was checked:** `reluva-tool nightfire host` on a retail 1.0
  install, on the instruction clock, with the same result each run, and
  the game-files test's `host` and `level` steps
  ([TESTING.md](../TESTING.md#the-game-files-test)); and
  `nightfire.unit.host` on made-up DLLs at the game's modules' bases.

## Open questions

- How many draw lists the retail launcher gives the renderer.
- The host block's functions not yet reached, and the renderer's file
  callbacks (its slot 0x00), slot by slot: Phase 4's
  ([PLAN.md](../PLAN.md#phases)).
- The sizes the launcher gives the memory bank and the engine's heap,
  and what its `-hunk` and `-heap` switches set.
- What the start's seventh argument, a byte, does.
- What the GUI's host block's entries at +0x18 and +0x1c do.

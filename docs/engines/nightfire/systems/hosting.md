# James Bond 007: Nightfire: the hosted game

> **Status:** partial · **Code:** `src/engines/nightfire/host/` · **Checked against:** the game's plain modules, and a retail 1.0 install run in Reluva's emulator · **Confidence:** what the modules expect of their caller from the code; the launcher's part inferred unless marked

## Overview

Reluva runs the game's own DLLs in its x86 emulator and does what the
game's launcher, `Bond.exe`, would do, without running it
([PLAN.md](../PLAN.md#decisions)). This page is that host: what the DLLs
expect of their caller, where everything goes in memory, what the game
sees of files, the registry and the network, and how far it gets. So
far the game's modules all load and the engine's start runs until it
first asks for the renderer.

## How it works

### What the launcher does

The launcher's own code is encrypted, so what it does is worked out from
what the DLLs expect of their caller: their exports, their imports and
the code that calls them ([research/modules.md](../research/modules.md)).
In order:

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
3. **`RenderD3D.dll`** is loaded, and its renderer made with
   `CreateRender` (0x440102d0). The engine's host block holds a renderer
   at +0x0c, whose table it calls 83 times
   ([research/modules.md](../research/modules.md#enginedlls-one-export)),
   so that is taken to be the one the launcher made *(inferred)*.
4. **`GUI.dll`**: `GUI_api(1, 0x14, table)` (0x45014470) fills a table of
   its version, its size and three functions, Init, Shutdown and the
   menus' manager. Init (0x450143e0) takes a block of 16 dwords that must
   start with 1 and 0x40, copies it, makes the manager, and seeds the C
   runtime's random numbers with the time (0x4501441e–0x4501442b); it
   calls nothing in the block.
5. **`engine.dll`**: `Sys_EngineAPI(1, 0xb8, table)` (0x43095640) fills
   the engine's table, then the launcher calls its start (entry 23,
   0x43094c10) and the start's second stage (entry 15, 0x43094ee0, no
   arguments), which runs the config scripts.

**The engine's start** takes eight arguments, cdecl, and returns 1:

| Argument | What |
|---|---|
| 1 | The command line: copied, up to 1 KB (to 0x44b7b5c8), and split at blanks into at most 50 words (0x43094d10) |
| 2, 3 | The engine's heap: its address and its size in bytes, which the start keeps for its heap (0x4309a4b0, at 0x44b8073c and 0x44b80744) and prints in megabytes (0x43058586–0x430585a2). The launcher allocates it *(inferred)* |
| 4 | The host block, 0x60 bytes, copied (to 0x44b7af00): renderer objects at +0x0c to +0x14, then the launcher's functions ([research/modules.md](../research/modules.md#enginedlls-one-export)) |
| 5 | Where the window's handle is (kept at 0x44b7ace8) |
| 6 | A byte: when set, the master server list's set-up (0x43094dc1) |
| 7 | A byte, handed on to the engine's set-up (0x43094d9e); what for wasn't followed |
| 8 | A folder searched before the install, copied, up to 1 KB (to 0x44b7b9c8); not used when it's empty (0x43040f02) |

The current folder must be the install's: the start takes it as the base
folder (`GetCurrentDirectoryA`, 0x43094c98), dropping a final `/`, and
finds `bond/` below it. Then (0x43058470) it sets up its heap and its
file system (0x43042ac0), which opens `bond/assets.007`, then calls
0x43028110, which makes the first call on the renderer at +0x0c, its
table's slot 0x1c (0x43027e01). Winsock is
started later in the same start (`WSAStartup` for version 1.1,
0x43068a02, called at 0x43058568), single player or not.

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
  threads, the C runtime, the media libraries, Winsock and Windows XP's
  calls. It maps the launcher's modules (`launcherModules()`,
  `src/engines/nightfire/host/layout.cpp`) where
  [The memory layout](#the-memory-layout) puts them, then on the main
  thread runs each DllMain, doing after each what the launcher does: the
  memory bank after `Platform.dll`'s, the GUI's start after `GUI.dll`'s,
  and after `engine.dll`'s the engine's table, its start and the second
  stage. There's no EXE (`Win32Process::runWithoutExe`).
- **What it doesn't give yet** stops the run, saying what was asked for:
  the renderer objects are tables whose every slot stops it, naming the
  slot, and so are the host block's functions and GUI's host block. The
  window's handle is 0.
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
  where it stopped and why, the datagrams lost, and with `-count` the
  instructions run in each module. `-save` gives the save folder (a
  temporary one if not), `-args` the engine's command line, `-heap` and
  `-membank` their sizes in MiB, `-clock` the instructions to the
  millisecond, `-limit` a limit on instructions, and `-log` logs the
  files opened and the program's output.

**How far it gets.** On a retail 1.0 install every DllMain runs, the
memory bank and the GUI start, and the engine's start runs, about 206
million instructions, most of them in `Platform.dll`, `Containers.dll`
and `Streams.dll`. It stops at the engine's first
call on the renderer at +0x0c, its slot 0x1c, returning to 0x43027e04:
the renderer needs a window and a Direct3D device, which are later
steps' ([PLAN.md](../PLAN.md#phases)). Nothing is written but
the per-user folder, which the engine makes, and Winsock isn't started
yet.

## Sources and checks

- **Where the facts come from:** the code of `engine.dll`,
  `Platform.dll` and `GUI.dll` at the addresses given (at their own
  bases), and their exports and imports; of `Bond.exe`, only its import
  table and the readable strings of its `.rdata`.
- **How it was checked:** `reluva-tool nightfire host` on a retail 1.0
  install, on the instruction clock, three times with the same result,
  and the game-files test's `host` step
  ([TESTING.md](../TESTING.md#the-game-files-test)); and
  `nightfire.unit.host` on made-up DLLs at the game's modules' bases.

## Open questions

- What the launcher's renderer, window and host functions are, slot by
  slot: Phase 4's ([PLAN.md](../PLAN.md#phases)).
- The sizes the launcher gives the memory bank and the engine's heap,
  and what its `-hunk` and `-heap` switches set.
- What the start's seventh argument, a byte, does.
- What GUI.dll's host block holds past its first two dwords.

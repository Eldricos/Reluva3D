# James Bond 007: Nightfire: the modules and how the game starts

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From the plain modules of a retail 1.0 install, read in their disassembly,
and from `Bond.exe`'s PE headers, import table and `.rdata` strings only.
Addresses are at each module's preferred base. Nothing was run.

## The modules

| Module | Preferred base | What it is | Who loads it |
|---|---|---|---|
| `Bond.exe` | 0x400000 | The launcher, wrapped by SafeDisc 2 | the player |
| `engine.dll` | 0x43000000, to 0x44baa000 | The engine; exports only `Sys_EngineAPI` | `Bond.exe`, by name *(inferred)* |
| `RenderD3D.dll` | 0x44000000 | Direct3D 8 renderer behind C++ interfaces, and DirectShow movies into a texture | `Bond.exe`, by name *(inferred)* |
| `GUI.dll` | 0x45000000 | The menu system: `GUI_api`, plus 200 exported classes | `Bond.exe` (`GUI_api`); `engine.dll` also imports from it |
| `bond/dlls/game.dll` | 0x42000000 | The server side: entities, AI, rules | `engine.dll`, `LoadLibraryA` at 0x43095302 |
| `bond/cl_dlls/client.dll` | 0x41000000 | The client side: HUD, input, prediction | `engine.dll`, `LoadLibraryA` at 0x4302c277 |
| `Platform.dll` | 0x10000000 | Gearbox's runtime: memory banks, strings, files, threads; 440 exports | every Gearbox module, statically |
| `Containers.dll`, `Streams.dll` | 0x10000000 | Lists and trees; streams and the archive reader | statically |
| `Audio.dll` | 0x10000000 | DirectSound 8 device, 25 exports | `engine.dll`, by name (0x430014ef) |
| `AudioFilterOgg.dll`, `AudioFilterWav.dll` | 0x10000000 | Decoders, two exports each | `Audio.dll`, by a formatted name (0x10001404) |
| `zlib.dll`, `ogg.dll`, `vorbis.dll`, `vorbisfile.dll` | 0x10000000 | Third-party libraries | statically |
| `msvcrt.dll` | 0x78000000 | Microsoft's C runtime, used only by the Vorbis DLLs | statically |
| `GbxRuntime.dll`, `d3dx8d.dll` | 0x45000000, 0x400000 | Imported and named by nothing | nobody *(inferred)* |

- `engine.dll`'s image is 0x1baa000 bytes, almost all of it a zero-filled
  `.data` of virtual size 0x1a79db8. It covers `RenderD3D.dll`'s base, so one
  of the two is always relocated; `GUI.dll` and `GbxRuntime.dll` share a base
  too. Every DLL has relocations; `Bond.exe` has none.
- The modules were linked between 2002-06-19 (`GbxRuntime.dll`) and
  2002-11-13 (`engine.dll`, `client.dll`), but for the Ogg and Vorbis
  DLLs (2001-12-31), `d3dx8d.dll` (2001-10-16) and `msvcrt.dll`
  (2000-03-07), by their PE headers.
- `GbxRuntime.dll` is `Platform.dll`'s runtime built again with cdecl
  names; nothing imports it. `d3dx8d.dll` is a debug D3DX 8;
  `RenderD3D.dll` links its own D3DX code. Both are leftovers *(inferred)*.

## Bond.exe, from what may be read of it

Its sections are `.text`, `.rdata`, `.data`, `.rsrc` and SafeDisc's
`stxt774` and `stxt371`. Its import directory (0x424f80) lies in `stxt371`
and names ten functions: five of `KERNEL32`'s, one each of `USER32`,
`GDI32`, `ADVAPI32` and `ole32`, and `Platform.dll`'s `strstrx`. Everything
else must be found by name at run time *(inferred)*. Its `.rdata` is
unencrypted (entropy 5.57); file offset equals RVA there, so a string's
address is 0x400000 plus its offset.

What its `.rdata` strings show it does, each *inferred* from the string
alone, since its code is never read:

- **Loads the three modules by name** (0x415ae0, 0x415af0, 0x415af8), finds
  `RenderD3D.dll`'s six `CreateRender*` exports (0x41547c–0x4154fc),
  `Sys_EngineAPI` (0x415800) and `GUI_api` (0x415810), and has an error
  message for each failure (0x415818–0x4158ac).
- **Makes the window:** class name at 0x415528, registered wheel message at
  0x415b58.
- **Opens menu scripts** under `gui/Scripts/` itself (0x415384–0x415414,
  0x415a28).
- **Plays the first mission's intro movie** (0x4158d8), and **asks for
  disc 2** when the movies aren't installed (0x4159dc, 0x4159ec).
- **Runs a dedicated server's console,** with switches for an outside
  controller's handles (0x415740–0x415754) and the messages of its setup
  (0x4156b0–0x415712).
- **Takes `+map` and `+connect`** on its command line (0x415b04, 0x415b0c).
- **Reads the display settings** the engine writes (0x415934–0x4159a0).
- **Sets up `Platform.dll`'s memory banks** first: the decorated names of
  their start and stop are among its strings (0x4180b8–0x4181b4).

Its `.rsrc` holds one icon (group 101) and one dialog (102), with no
version resource.

## engine.dll's one export

`Sys_EngineAPI(int version, int size, void *out)`, at 0x43095640, cdecl:
it returns 0 unless the version is 1 and the size 0xb8; otherwise it copies
46 dwords from 0x4310c580 into `out` and returns 1. The block is the
version, the size and 44 function pointers. No interface object comes back.

The entries, numbered from the block's start *(from the code unless
marked)*:

| Entry | Offset | Address | What it does |
|---|---|---|---|
| 2 | 0x08 | 0x43046480 | Makes a string console variable |
| 3 | 0x0c | 0x43045f60 | Registers a console item |
| 4 | 0x10 | 0x43045a50 | Finds a console variable by name |
| 5 | 0x14 | 0x430463a0 | Adds or replaces a console item *(inferred)* |
| 6 | 0x18 | 0x43045cc0 | Inserts into the console registry, refusing a duplicate name |
| 7 | 0x1c | 0x430282e0 | Loads a model *(inferred)* |
| 8 | 0x20 | 0x43026b00 | Releases a model |
| 9 | 0x24 | 0x430204b0 | Makes a material from its techniques (see [formats.md](formats.md)) |
| 10 | 0x28 | 0x43094e80 | The client's connection state *(inferred)* |
| 11, 12 | 0x2c, 0x30 | 0x4303d820, 0x4303d930 | Adds and inserts console text |
| 13, 14 | 0x34, 0x38 | 0x43043870, 0x43043a50 | Console print, developer print |
| 15 | 0x3c | 0x43094ee0 | The second stage of starting: runs the default and the player's config scripts |
| 16–18 | 0x40–0x48 | 0x43094ed0, 0x43094ec0, 0x43094ea0 | Each sets a flag; what for, unknown |
| 19 | 0x4c | 0x43095040 | Whether the game is paused *(inferred)* |
| 20 | 0x50 | 0x43059090 | Runs one frame: a float time, an int, and where to say "quit"; guarded by `setjmp` |
| 21 | 0x54 | 0x430578d0 | Status for the dedicated console *(inferred)* |
| 22 | 0x58 | 0x430588b0 | Shuts down |
| 23 | 0x5c | 0x43094c10 | Starts the engine (below) |
| 24 | 0x60 | 0x43055c20 | Sets two ints the mouse code reads *(inferred: the window's size or centre)* |
| 25–28 | 0x64–0x70 | 0x43095570… | Forward to the client's mouse entries (activate, clear, deactivate, buttons) |
| 29 | 0x74 | 0x43095050 | Does nothing |
| 30, 31 | 0x78, 0x7c | 0x43060d40, 0x430616c0 | Clears key states; a key event |
| 32, 33 | 0x80, 0x84 | 0x4305f950, 0x4305e380 | Character and other input events, to the menus or the console *(inferred)* |
| 34–36 | 0x88–0x90 | 0x43094fe0… | Set focus and pause bytes *(inferred)* |
| 37 | 0x94 | 0x430707a0 | Writes the player's config |
| 38 | 0x98 | 0x430949d0 | Seconds, from `QueryPerformanceCounter` |
| 39, 40 | 0x9c, 0xa0 | 0x43081b80, 0x43081b90 | Call through an object at 0x449be60c; unknown |
| 41, 42 | 0xa4, 0xa8 | 0x43042ee0, 0x43042f00 | Load a whole file, with two kinds of allocation |
| 43 | 0xac | 0x43040e00 | A file helper |
| 44 | 0xb0 | 0x43040cc0 | Expands a relative name to a full path (its message names it `COM_ExpandFilename`, 0x430e8b54) |
| 45 | 0xb4 | 0x43061640 | A second key-event entry |

**Entry 23** takes eight arguments: the command line, two unknown values, a
0x60-byte host block, a pointer to the window handle, a flag, another flag
and a string. It returns 1.

- The command line is copied (1 KB, to 0x44b7b5c8) and split into at most
  50 words.
- The host block is copied to 0x44b7af00 (0x43094c24); its first two dwords
  are never read.
- The base folder comes from `GetCurrentDirectoryA`, so the current folder
  must be the install's; the archive is opened by a relative path
  (0x430412c7).
- The first flag turns on the master-server setup (0x43094dcb–0x43094e4e).

**The host block,** 24 dwords, all of whose readers are in `engine.dll`
*(the callbacks' roles inferred from where they're called)*:

| Offset | Use |
|---|---|
| +0x08 | A byte: dedicated server |
| +0x0c | The renderer object (83 calls through its table) *(from the code)* |
| +0x10, +0x14 | Two more renderer objects |
| +0x18 | Makes a renderer material (called at 0x43020553; its arguments match `CreateRenderMaterial`'s) *(from the code)* |
| +0x1c | Makes a viewport (0x43051dd0–0x43051e05) |
| +0x2c | Plays a disc or music track (skipped under `-nocdaudio`, 0x43036edf) |
| +0x30, +0x34 | Called at sign-on |
| +0x38 | Called when not dedicated |
| +0x3c | Quit |
| +0x40 | Shows an error (0x43094884) |
| +0x44 | Launches a game; a false return is reported (0x4305a423) |
| +0x48 | Fills a 0x100-byte buffer with the multiplayer CD key (0x430316f7) |
| +0x4c | The game folder changed |
| +0x50 | Plays a movie from `movies\` (0x4305615d) |
| +0x54 | Refreshes the list of saves |
| +0x58 | Asks what the video card can do (0x430a2a7d) |
| +0x5c | A state query at connect (0x43033148) |

The order a launcher follows is *inferred* from all of this: set up the
memory banks; make the window; load `RenderD3D.dll` and make its renderer;
load `GUI.dll` and call `GUI_api(1, 0x14, ...)` and its Init; load
`engine.dll` and call `Sys_EngineAPI(1, 0xb8, ...)`; call entry 23, then 15;
each frame call entry 20 and feed input to entries 25–36; at the end call 37
and 22.

## The other interfaces

**game.dll.** The loader (0x43095a07) reads the game folder's
`liblist.gam` (0x430f2718) for the DLL's name, the game folder coming from
`-game` (default `bond`). The install has no loose `liblist.gam` (the
archive has one; see [Still open](#still-open)), and without one the
engine loads every DLL in `bond\dlls\` (0x43095c8b), at most 50. For each
it calls:

- `GiveFnptrsToDll` (stdcall, 0x43095300): `game.dll` (0x42072d00) copies
  0x248 bytes, 146 engine functions with no header, and keeps a second
  pointer at 0x42179128.
- `GetNewDLLFunctions` (0x43095d2b): the engine asks for 0x1c bytes, but
  `game.dll` (0x42031dc0) copies 0xcc, over engine data that follows
  (0x44b7af7c–0x44b7b02b). What that does wasn't followed.
- `GetEntityAPI` with the version 140 by pointer (0x43095d53): `game.dll`
  (0x42031d80) checks it and copies 0xcc bytes, 51 entries; the one at
  +0x74 names the game.

The engine also reads the DLL's export names (0x430699f0), so saves can
name functions by their decorated names; hence `game.dll`'s 656 exports,
332 of them decorated.

**client.dll.** `engine.dll` (0x4302c220) calls `HUD_ClientAPI(5, 0xc8,
...)`; `client.dll` (0x41012450) checks both and copies 50 dwords (version,
size, 48 functions). The engine then calls the table's +0x08 with its own
table: version 11, size 0x1a8, 104 functions; the client wants exactly
version 11 and at least that size. Known client entries: +0x0c shuts down;
+0x3c and +0x40 take and give back the mouse with
`SystemParametersInfoA`; +0x44 turns mouse buttons into key events from
0x154; +0x48 clears the mouse. `HUD_GetStudioModelInterface` is called at
0x4302c326.

**RenderD3D.dll.** Nine exports. `CreateRender` (0x440102d0) makes the
0x1ac8-byte renderer; the others take it, check its type at run time and
make features (0x44016740), materials (0x44017250), platform information
(0x44020c90), render targets (0x44020e70, 0x44021760, 0x44022140), video
textures (0x44028ea0) and viewports (0x44023520). The interface classes
are named in its RTTI. Movies go through a DirectShow filter graph
(0x44029d51, 0x4402a3e5) and the module's own linked copy of DirectShow's
video-renderer base classes, drawing into a texture.

**GUI.dll.** `GUI_api(1, 0x14, out)` at 0x45014470 copies its version and
size and three functions: Init (0x450143e0), Shutdown (0x45014440) and the
manager (0x45014460). Init wants a 16-dword host block beginning with 1
and 0x40, keeps it at 0x45030e18 and makes the 0x44-byte manager. Its
dwords from +0x10 are callbacks *(inferred)*. `engine.dll` derives nine
action classes from the GUI's action class (RTTI), which handle the menus'
game-side commands.

**Audio.dll.** The engine binds 24 of its 25 exports (0x4300154d–0x43001952)
and calls them from a sound thread of its own (0x430231f0).

## What the engine reads and writes outside the install

- **A per-user folder:** `SHGetFolderPathA` with 0x801c (local application
  data, made if missing), then `Gearbox Software\Nightfire\<game folder>`
  (0x43040fd7–0x4304101d). It heads the search path. The player's config
  and the saves, in its `SAVE` folder, go there (0x4305728b, 0x4305a90f).
- **The registry:** the region, under the local machine's Gearbox key,
  compared with "EN" (0x4309fffb–0x430a004f); six display values (width,
  height, depth, refresh rate, multisampling, vertical sync) written under
  the user's key (0x430a1a6b–0x430a1b10); GameSpy's registration value
  (0x430c1d20–0x430c1de0).
- **A patch version:** "1.0.0.0" unless a `sierra.inf` in the current
  folder gives another (0x43057ea0); this install has none.

## Versions, checks and protection

- Network protocol 51 (0x43036c85 and three more places); BSP version 42
  (0x430469c3); `engine.dll`'s version resource is 1.0.0.1.
- `libpng` 1.2.4 and `zlib` 1.1.4 are linked into `engine.dll`, by their
  version strings (0x430f4649, 0x430f5390) *(inferred)*.
- **No disc check outside SafeDisc:** `engine.dll` imports no
  `GetVolumeInformation`, its two `GetDriveTypeA` calls are in the C
  runtime (0x430c62d2, 0x430d75bc), and it has no disc prompt. The CD key
  it asks for (+0x48) is multiplayer's.
- **No anti-debugging** in the plain modules: no debugger-check imports, no
  reads of the process block, no `rdtsc`. `VirtualProtect` (0x430958c2)
  only makes a region writable.
- The console text routine (entry 11) tests the text against a few fixed
  words (0x4303d839–0x4303d893) that change input behaviour; they look like
  test hooks *(inferred)*.

## Still open

- The roles of the host block's +0x00, +0x04, +0x10 and +0x14, and of each
  callback for certain.
- Entry 23's second, third, seventh and eighth arguments.
- `GUI.dll`'s host callbacks.
- Most client entries, and engine entries 16–18, 24, 32–36, 39 and 40.
- Which of `engine.dll` and `RenderD3D.dll` loads first, and so which is
  moved.
- Whether the loader at 0x43095a07 can see the archive's `liblist.gam`, or
  only a loose one.

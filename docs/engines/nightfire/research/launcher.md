# James Bond 007: Nightfire: the launcher's part, from the demo and from running

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From the demo's own `Bond.exe`, which isn't protected (its sections
are `.text`, `.rdata`, `.data` and `.rsrc`; 94,208 bytes, MD5
37061ca17c37fbbc6f45473b3a7bd1b2, linked 2002-09-17 by its header),
taken from the official demo's installer, and known as its `Bond.exe`
by the installer script's order and the size
([discs-and-install.md](discs-and-install.md)), read in its
disassembly; the retail modules read again where the demo's launcher
calls them; and what Reluva's emulator showed of a retail 1.0 install
running ([systems/hosting.md](../systems/hosting.md)). Addresses with no
module named are the demo's `Bond.exe`'s, at its base, 0x400000. The
demo is the source of every launcher fact here; its code isn't copied,
only what it does is described.

The demo's engine is an earlier build than the retail one: its engine's
table is 0xb4 bytes, not 0xb8, and its memory bank takes only a size. So
every slot below was checked against the retail modules' code before
the host relied on it, and the notes say where the two differ.

## What the demo's launcher does, in order

From its `WinMain`'s body (0x403453–0x4038b0) *(from the code)*:

1. **The memory bank and the engine's heap:** `-heap` gives the
   engine's heap in MiB (28 if not given, 0x415048), `-hunk` the bank's
   (128, 0x415044); the bank is started with the hunk's size in bytes.
2. **The modules, by name:** `engine.dll` (0x4027d0), `GUI.dll`
   (0x402880) and `RenderD3D.dll` (0x4014b0), whose six makers it finds
   by name (0x4013d0, kept at 0x415f38–0x415f4c).
3. **The renderer opened** (0x401890): the renderer, its features and its
   platform information made; the platform information told what makes
   the window (0x401530), what takes it down (0x4014d0) and what's told
   it's active (0x401680); the renderer started with the platform
   information; the features set: full screen, vertical sync, width,
   height, depth, refresh rate and multisampling, from the registry's
   display values, the width and the height by the features' slots 0x1c
   and 0x24 (0x40197b, 0x401988: the retry at 640 by 480 below sets the
   same two); the features given; and the device opened. If that
   fails it tries again at 640 by 480 and 16 bits, and logs each try.
   Once the device is open it logs the mode it got, then calls the
   renderer's virtual base's first slot with 5 (0x401b36–0x401b4b): the
   number of draw lists the renderer keeps (below).
4. **The window** (0x401530): a class with its own window procedure
   (0x401f40), the window a popup of the size asked for. Its procedure
   takes the mouse when the application is activated (0x402075, calling
   0x401060), and turns the wheel's registered message into key events
   through the engine's entry 31 (0x401f66–0x401f9c); its other messages
   weren't followed.
5. **The engine's host block** (0x402950), at 0x416168, 24 dwords:

   | Offset | What the demo puts there |
   |---|---|
   | +0x00, +0x04 | 1 and 0x60 |
   | +0x08 | A byte: dedicated server |
   | +0x0c, +0x10, +0x14 | The renderer, its platform information, its features |
   | +0x18, +0x1c | `CreateRenderMaterial`, `CreateRenderViewport` |
   | +0x20, +0x24 | Its own two (0x4017f0, 0x401810), each calling the renderer's virtual base's slot: in retail, the device's check each frame (`TestCooperativeLevel`, 0x440242a0) and the end of a frame's counts (0x440240c0) |
   | +0x28 | Takes or lets go of the mouse (0x401060) |
   | +0x2c–+0x38, +0x4c | Return at once (0x401090–0x4010c0, 0x401050) |
   | +0x3c | A fatal error (0x4010d0) |
   | +0x40 | A function set twice; the second, 0x4026b0, wins |
   | +0x44 | Returns 1 (0x401000): a game may be launched |
   | +0x48 | The CD key: a fixed key of the demo's own copied into the buffer, its length given, the dedicated byte cleared (0x401010) |
   | +0x50 | A movie: the menus' manager shows a movie element with the path (0x401160) |
   | +0x54 | 0x4011a0, through the menus' manager; not followed |
   | +0x58 | 0x4039f0; not followed |
   | +0x5c | The menus' manager, from GUI.dll's table |

6. **The GUI's host block** (0x402a70), 16 dwords *(entries numbered
   as retail's, which the demo's table matches as far as these go,
   inferred from its offsets)*: 1 and 0x40, the
   renderer and its features, then the engine's entries 9 (a material
   by name), the renderer's video textures' maker, entries 7, 8, 13, 11,
   12, 4, 41, 42, 43 and 44 (by their offsets 0x24, then 0x1c, 0x20,
   0x34, 0x2c, 0x30, 0x10, 0xa4, 0xa8, 0xac, 0xb0), and GUI.dll's Init
   called with it. The retail GUI reads them the same way: +0x10 with a
   name (0x4500a74c), +0x14 with the renderer (0x4500c50c), +0x18 with a
   material and three bytes (0x4500aabf), +0x30 and +0x38 as the file
   helpers (0x4500194e, 0x4500182e).
7. **The engine started:** entry 23 with the command line, the heap,
   the host block and where the window's handle is (0x4169fc); then
   entries 24, 36 and 15; the window shown; entry 25.
8. **The menus:** through the menus' manager, the intro script loaded,
   the main menu's launch run and the result shown *(the order from the
   code, what each does inferred from the names it passes)*.
9. **The command line's `+` commands** (0x402d40): each `+word args`
   becomes `word args` and a newline, given to entry 11 as console text.
   So `+map <name>` is the map's console command.
10. **The frame loop** (0x4037d0–0x4038b0): Windows' messages first, then
    entry 20 with the seconds since the last frame (its timer at
    0x402c20) as a float, 1, and a word for the engine to say it's
    quitting in; 4 there, or a result of 3, ends it. After each call it
    calls the renderer's virtual base's slot 0x10 (0x40388f–0x4038a3),
    which empties the draw lists; the retail engine calls the same slot
    itself at the end of each frame it draws, through the host block's
    +0x24 (0x4305201b), so Reluva doesn't call it again.

## The retail renderer, where it differs

`RenderD3D.dll`'s renderer table (0x44092b1c) has a slot at its start
that the demo's lacks, 0x44010870, which keeps three callbacks at
+0x1780–+0x1788: a file's load (a name, then where its data and size
go) and its release, for textures (0x4401b432, 0x44017130). So the
demo's slots 0x00, 0x04 and 0x0c are retail's 0x04, 0x08 and 0x10
*(from the code; the start, the features and the device seen working
by running)*. The open (0x44011160) makes the window through
0x44010aa0, which calls the window's maker with the platform
information's +0x1c, the full-screen byte, the width and the height
(0x44010b5c), unless +0x20 holds a window already; the window's handle
is then at +0x20. The platform information (0x44092530) keeps the
window's maker at +0x10, its end at +0x14 and the activation's callback
at +0x18.

The engine calls the pair through its own block (0x43052006–0x4305201b):
`+0x20`, then `+0x24` unless a console variable is set.

**The draw lists.** The renderer's virtual base (its table at
0x44092ad0, each slot a thunk to the base) keeps the lists a frame is
drawn from. Slot 0x00 (0x44024160) sets how many, allocating each;
0x04 (0x44024220) gives a list its viewport; 0x08 (0x44024240) adds an
item to a list, up to 9,999, and refuses one for a list it doesn't
have; 0x0c (0x440242a0) is the frame: the device checked, the target
cleared (0x44024400), the scene begun, each list drawn with its
viewport, then ended and presented (0x44024470, 0x44024880); 0x10
(0x440240c0) empties them *(from the code)*. The engine adds to list 3
(0x4304a5f6) and the GUI to list 5 (0x45010540), and the engine sets
lists 0 to 5's viewports (0x430521e4–0x43052259). No call of slot 0x00 was found in the engine, the GUI or the renderer
(`client.dll` wasn't searched): the launcher sets the count, as the
demo's does with 5. With none, every item is refused, and each
frame is cleared and presented with nothing drawn.

## What running showed

On a retail 1.0 install in Reluva's emulator, with the host doing what
the demo's launcher does *(seen running)*:

- The engine loads `Audio.dll` by name after looking for it with
  `FindFirstFileA` (`Platform.dll`, 0x100058c0); `Audio.dll` imports
  DirectSound 8's maker by ordinal 11; the Ogg filter imports
  `vorbisfile.dll`, which imports `vorbis.dll` and `ogg.dll`, so Windows
  would load all three with it.
- `map m1_austria01`, given as console text after the second stage,
  spawns the map's server: its world, graph, entities and resources
  load, about 12 billion instructions on the instruction clock, most in
  `RenderD3D.dll` (textures converted, locked and unlocked) and
  `engine.dll`.
- **The CD key gates single player too.** With no key the engine logs
  that the key's length is bad and sends an empty certificate
  (0x430317c3); its own server, at the local player's connection
  (0x4308b6ac), checks its certificate (0x43084390): an empty one is
  refused, and with protocol 2 one not 32 characters long, the player
  turned away (0x43084470), the local player included. The game is never joined,
  and each frame is cleared to black and presented with no draw call.
- With a made-up key, in a run not committed, the local player was let
  in and signed on (the sign-on's second stage, 0x43031d70, which starts
  the movie named by a console variable, 0x430560d0), and the server ran
  its AI; still, in 600 frames the renderer made no draw call.
- **Why nothing was drawn** (attempt 2). Followed from the engine's
  frame: once the client is active (its state, 0x431191b0, at 5, and the
  sign-on, 0x4311c6c8, at 2: 0x43096cf8–0x43096d0c, from the 41st frame
  of `m1_austria01`), the view is worked out each frame (0x43096cd0,
  0x430519a0, 0x43051900) and the engine, the client and the GUI add
  some 230 items a frame to the renderer's lists; but every one was
  refused, as the renderer had been given no lists. The demo's launcher
  gives them (above); with 6, the level is drawn
  ([TESTING.md](../TESTING.md#attempt-2)). The window's activation and
  the menus weren't needed for it.

## Where the original's key comes from

- **The install.** The retail setup's script (on disc 1, a Wise
  installer) has no key prompt of its own: it runs EA's program
  `EA Support/James Bond 007 Nightfire_Code.exe`, whose strings name a
  "CD Serial Number Request" and a registry key under
  `SOFTWARE\Electronic Arts\` ending `\ergc`. So the key is asked for
  once, when installing, and kept in the registry *(inferred, from the
  strings of both)*.
- **Every run.** The retail launcher passes it at +0x48, by the engine's
  call there; how it reads it is in its encrypted code, so not known.
  The demo's launcher gives a fixed key instead (0x401010).
- **An earlier note** ([modules.md](modules.md)) calls the key +0x48
  gives multiplayer's. Running the game showed the engine checking it in
  single player too (above).

## Still open

- How many draw lists the retail launcher gives: the demo's 5 is too few
  for the retail GUI's list 5.
- The renderer's three file callbacks (its slot 0x00), never given.
- The host block's +0x28, +0x3c, +0x40, +0x54 and +0x58 in retail.
- The GUI's +0x18 and +0x1c, and entries 7 and 8, beyond their
  arguments.

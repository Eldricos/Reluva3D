# James Bond 007: Nightfire: plan

## Goal

The English retail release, 1.0, played from its own files with its own
code: the intro and the menus, all 9 missions (35 maps) from start to
finish with saving, loading, movies, music and sound, and multiplayer
(combat training, team combat training and capture the flag) between
copies of Reluva, with bots, through the LAN browser and by direct
connection. Other releases are found, and run as the player's own copy,
with no claim.

The game's engine, renderer, menus, sound and its two game DLLs are plain
x86 code; only its launcher, `Bond.exe`, is wrapped by SafeDisc. So
Reluva hosts every one of the game's DLLs in its x86 emulator and plays
the launcher's part itself, in native code, never running `Bond.exe`
([Decisions](#decisions)). What the game's files are is in
[systems/game-files.md](systems/game-files.md).

## Phases

Each phase ends with something that runs, is tested and is committed.

0. **The decisions** (in progress): the rows in
   [Decisions](#decisions), the first six (the approach, the order, the
   gate, `Bond.exe`, the launcher's part and the CD key) agreed with the
   maintainer. Since then: the gate's reference machine, the
   maintainer's own (see [The gate](#the-gate)); and the launchers of
   the official 1.1 patch and the demo, checked by their section tables
   alone. The demo's `Bond.exe` is plain, so the launcher's part can be
   written from it; 1.1's is wrapped as 1.0's is, and its dedicated
   server's `Bond_ded.exe` is plain
   ([discs-and-install.md](research/discs-and-install.md#later-releases)).
1. **The engine's start, detection and import** (in progress): the
   template; the 1.0 release recognised by four files, any other by
   their names; the launcher's details, icon, name, Verify Game Files and
   capability reasons; Import Game from the install or CD 1, and CD 2,
   Missing Content for the mission movies, and the readme; these pages
   ([systems/game-files.md](systems/game-files.md),
   [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md),
   [UNCONFIRMED.md](UNCONFIRMED.md), [TESTING.md](TESTING.md)); the
   research notes ([research/](research/README.md)), how the facts were
   found ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md)) and the survey
   scripts ([tools/nightfire-re/](../../../tools/nightfire-re/README.md)).
   Left: the maintainer's review and the merge. Done when Add Game finds
   an install, Import copies it, Verify names a missing file, and every
   check of the repository passes.
2. **The archive** (in progress):
   a reader for `bond/assets.007` (names in any case, its directory's
   MD5 checked) with the loose files of `bond/` above it, a page for its
   format ([formats/assets.md](formats/assets.md)), tests on archives
   made in code (a bad header, a bad digest, cut short, a bad zlib
   stream, a wrong size), an engine command to list, extract and check
   it, Verify Game Files inflating every entry, and the game-files
   test's first steps. Done: the reader, checked on a retail 1.0
   install against every count in
   [research/archive.md](research/archive.md); `bond/`'s loose files
   over it; `reluva-tool nightfire archive-list`, `archive-extract` and
   `archive-check`; Verify reading the whole archive; and the game-files
   test's `release` and `archive` steps, with their records. Left: the
   maintainer's review and the merge.
3. **A staged spike, then the gate** (in progress): time-boxed. The box,
   set by the maintainer ([Decisions](#decisions)): once every module
   loads, the level step has three attempts to draw a frame of
   `m1_austria01`. If the third still can't, the spike stops, and what
   blocked it is recorded before anything else is decided.
   - **First, in the shared emulator,** each its own commit with docs and
     tests: the 8 Windows functions the game imports that Reluva lacks,
     with a new OLEAUT32 stand-in; `SystemParametersInfoA`'s mouse
     settings; a main thread started without an EXE; guest instructions
     counted by module; and a Direct3D 8 option to report fewer
     capabilities. Done: all five
     ([windows.md](../../common/x86/windows.md),
     [cpu.md](../../common/x86/cpu.md),
     [directx.md](../../common/x86/directx.md#direct3d-8)): the
     functions, `FatalAppExitA`, `GetQueueStatus`, the clipboard (always
     empty), MSVCRT's `ldexp` and OLEAUT32's `SysAllocString` and
     `SysFreeString`; the mouse's settings, kept for the process;
     `Win32Process::runWithoutExe`; `countByModule`; and
     `DirectX::direct3D8Caps`' three profiles, the gate's.
   - **Every module loaded,** in order, with saves and every file the game
     writes under the save folder, the registry seeded, and Winsock made
     without a network (the engine starts it in single player too). The
     memory layout chosen and recorded here. Done
     ([systems/hosting.md](systems/hosting.md)): the launcher's seven
     modules loaded in its order, each DllMain run, `Platform.dll`'s
     memory bank and the GUI started, and the engine's start run until it
     first calls the renderer; the install as drive C,
     everything written going to the save folder; the registry's region
     and display seeded from Reluva's settings; Winsock on a network of
     none; `reluva-tool nightfire host`; and the game-files test's `host`
     step. **The memory layout:** 2 GiB; `engine.dll` at its own base,
     0x43000000, and `RenderD3D.dll`, which asks for a place inside it,
     moved after it, to 0x44bb0000; the DLLs that share 0x10000000 one
     after another from there up; the engine's heap, 64 MiB, at 0x20000000;
     the memory bank, 128 MiB, and the process's heaps from the bottom;
     the main stack at the top
     ([The memory layout](systems/hosting.md#the-memory-layout)).
   - **A level from the command line:** `m1_austria01`, then a map heavy
     with shaders, without the menus. The gate is measured here
     ([The gate](#the-gate)). **Attempt 2 of 3 made; a frame drew.**
     Attempt 1: the renderer opens its device in a window of Reluva's,
     the engine starts with the GUI, `map m1_austria01` spawns the map's
     server and loads the level, and frames are presented, as the demo's
     plain launcher does it ([research/launcher.md](research/launcher.md));
     two emulator fixes on the way (a search listing a drive's own files
     beside the writable copies, and `LoadLibraryA` loading a DLL's
     imports). Without a CD key the engine's own server turned the local
     player away, and even with one nothing was drawn
     ([TESTING.md](TESTING.md#attempt-1)). Attempt 2: the player's own CD
     key, entered once in a Reluva option, kept secret and passed at
     every start, as the maintainer decided; and the renderer told how
     many draw lists to keep, as the demo's launcher does, without which
     it refused everything it was given. `m1_austria01` draws, and so
     does the shader-heavy `m4_infiltrate05`; the gate's first
     measurement, in a container, is only indicative
     ([TESTING.md](TESTING.md#attempt-2)). On the reference machine, a
     first run: `m4_infiltrate05` at 34.1 frames a second,
     `m1_austria01` at 16.4, between a no-go and a go
     ([TESTING.md](TESTING.md#the-gate-on-the-reference-machine-a-first-run)).
     **Everything the gate records is now measured** by
     `reluva-tool nightfire host -gate`: each frame's wall clock split
     by where it went, the frames' percentiles and worst, the draws only
     the processor draws, underruns with the sound mixed at real time,
     1024×768 and the three profiles, the load times with native code
     for the blocks and without, and the refused calls
     ([TESTING.md](TESTING.md#how-to-run-the-gate)). The techniques are
     listed by Direct3D 8's states, not by material, which the renderer
     keeps to itself. In a container, indicative only, the time goes to
     Reluva's Direct3D 8 more than to the emulator: `m1_austria01`'s to
     its vertex shading, `m4_infiltrate05`'s to the draw threads
     ([TESTING.md](TESTING.md#the-gates-measurements-in-a-container)).
     On the reference machine, the whole set: `m4_infiltrate05`
     passes at 640×480; `m1_austria01`, at 19 to 22 frames a second,
     is between a go and a no-go, half its frame Reluva's vertex
     shading on the main thread; the loads are about 30 seconds and,
     for `m7_island03`, 43
     ([TESTING.md](TESTING.md#the-gate-on-the-reference-machine-the-whole-set)).
     Next, by the gate, the remedies it names: vertex shading off the
     main thread, the GPU's drawing set up in the tool, the worst
     frames, then the loads; then measured again. **The first is
     made:** vertices shaded on the draw threads, 16 at a time, the
     frames the same; in the container `m1_austria01` went from 15.1
     frames a second to 18.0, its frame then the game's code and the
     draw threads' rasterizing. The second: the tool sets up the GPU,
     untested, as the container has none. The third: the worst frames,
     listed by `-slowest`, are the game's own, decoding its music in
     `vorbis.dll` as the level starts and every few frames after. The
     fourth, the loads: most of their instructions are the renderer
     compressing its textures, in two pages of `RenderD3D.dll`; native
     stand-ins for them are left for a session of their own. The set
     measured again in the container: `m1_austria01` from 13.5 frames a
     second to 16.7, `m4_infiltrate05` from 27.2 to 31.0
     ([TESTING.md](TESTING.md#the-gates-measurements-in-a-container-after-the-remedies)).
     Again on the reference machine: `m1_austria01` 20.0 frames a
     second, as the game's thread now waits for the draw threads, which
     do its shading; on the GPU 16.4, `m4_infiltrate05` 63.3; so still
     between a go and a no-go. Next: the stand-ins' cost in the worst
     frames, the game's code overlapping the drawing, and vertex and
     pixel shaders on the GPU; then the loads
     ([TESTING.md](TESTING.md#the-gate-on-the-reference-machine-after-the-remedies)).
     **Those are made, but the loads and the GPU's pixel shaders:** the
     worst frames' stand-ins named by `-slowest`, the file lookups among
     them made cheaper; a windowed `Present` showing the frame before,
     so the game's code runs beside the drawing; on the GPU, vertex
     shaders on the draw threads, untested on a real GPU. In the
     container `m1_austria01` went from 16.7 frames a second to 25.6,
     `m4_infiltrate05` from 31.0 to 50.1
     ([TESTING.md](TESTING.md#the-gates-measurements-in-a-container-round-2)).
     Next: the gate again on the reference machine.
     **Again on the reference machine:** `m1_austria01` 27.9 frames a
     second, `m4_infiltrate05` 53.1; without pixel shaders 30.3 and
     58.8, over the line, but with a worst frame over 50 ms on each,
     the autosave's file calls and the music's start, and
     `m7_island03`'s load 38.5 seconds; so still between a go and a
     no-go
     ([TESTING.md](TESTING.md#the-gate-on-the-reference-machine-round-2)).
     Next: Reluva's file calls on Windows, the music's thread, then the
     loads. **Round 3, in the container:** the drives ask the host's
     file system as little as they can, a folder's names once read
     taken without asking on Windows, untested there; the music's start
     is the game's own thread's work, and guest threads run one at a
     time by design, so left as it is; `RenderD3D.dll`'s two block fits
     run natively, bit for bit, checked on every call of two maps'
     loads, `m7_island03`'s load from 39.7 seconds to 32.0 there
     ([TESTING.md](TESTING.md#the-gates-measurements-in-a-container-round-3)).
     Next: the gate again on the reference machine. **There, after
     round 3:** `m1_austria01` 28.0 frames a second, `m4_infiltrate05`
     58.6, no underruns, but the loads with native code for the blocks
     slower than round 2's, `m7_island03`'s 42.2 seconds, the native
     block fits losing on that build; the worst frames the music's
     start and the autosave's closes; so still between a go and a
     no-go
     ([TESTING.md](TESTING.md#the-gate-on-the-reference-machine-round-3)).
     Next: the load's regression, the music decoded natively, and the
     autosave's closes off the game's thread. **Round 4, in the
     container:** the regression not found there, the native block fits
     still winning; they now go untimed, and `-gate` loads each map with
     the renderer's own fits too, saying where each load's time goes;
     the music decoded by stb_vorbis on the wall clock, within 1 in
     32768 of the game's, its start from 37 million instructions to 13;
     the files the game writes closed off its thread on Windows,
     untested there
     ([TESTING.md](TESTING.md#the-gates-measurements-in-a-container-round-4)).
     Next: the gate again on the reference machine. **There, after
     round 4:** `m1_austria01` 27.3 frames a second, `m4_infiltrate05`
     54.8, and 69.6 on the GPU with its worst frame under 50 ms; the
     music's start down to 68 to 85 ms and the autosave's closes gone,
     those frames now the game's own code; but the sound underrunning
     on the draw threads, and the loads faster with the renderer's own
     block fits; so still between a go and a no-go
     ([TESTING.md](TESTING.md#the-gate-on-the-reference-machine-round-4)).
     Next: the underruns, the block fits' cost on that build, and the
     emulator's speed on the one-off frames. **Round 5, in the
     container:** the underruns reproduced by making the mixer late and
     gone with the play position waiting for it; the renderer's own
     block fits the default on Windows, and the compares' `std::isnan`,
     the likely cause of the native fits' cost there, gone; the one-off
     frames profiled, `ReadFile`'s checks of every block cut, but no
     1.2 to 1.5 times found; all untested on Windows
     ([TESTING.md](TESTING.md#the-gates-measurements-in-a-container-round-5)).
     Next: the gate again on the reference machine.
   - **Optionally, a dedicated server** on a deathmatch map with bots: the
     server's cost without Direct3D.
4. **The launcher's part and the menus** (after a go): the GUI's and the
   engine's host tables mapped, each slot with its meaning and
   confidence, on a systems page of its own; the menu scripts the
   launcher opens, in its order; movies skipped cleanly at first; keys;
   every way out writing `config.cfg` and shutting down; the engine's
   errors returned to the launcher. Done when the intro, the menus, a new
   game, the Escape menu and quitting work, one level change works inside
   mission 1, and a save and a load work through the menus.
5. **Single player,** in four steps: mission 1 played through, with
   input, sound, pacing and screenshots; saves, Continue Game, settings,
   controls and pause; movies; then all 35 maps. Done when all 9
   missions play from start to finish on the reference machine.
   **Alongside Phases 4 and 5,** after the gate, because the hosted game
   reads its own data: the data viewer's pages, and a reader for the
   maps (BSP version 42).
6. **Multiplayer:** Winsock on real sockets, the LAN browser, direct
   connection, listen servers and bots; the CD key as decided; the
   dedicated server's form chosen; GameSpy's listing stated unsupported.
7. **Finishing:** the rest of the
   [launcher checklist](../../launcher-integration.md#checklist), a whole
   playthrough by a person recorded in [TESTING.md](TESTING.md), these
   pages completed, and the compatibility set from it.
8. **Later:** patch 1.1's maps and its dedicated server, the demo, a
   wider field of view, and native stand-ins for the hot code the gate
   didn't call for.

### The gate

Fixed before anything is measured.

- **Setup:** the reference machine, the maintainer's: an Intel Core
  i7-6700K (4 cores, 8 threads), an NVIDIA GeForce RTX 2080 and
  Windows 10; a Release build with native code for
  the x86 blocks on; a stated number of draw threads; 640×480 and
  1024×768; sound and music on.
- **Scenes:** `m1_austria01` from its start, and one shader-heavy map
  (`m4_infiltrate05` or `m6_escape01`), each for 300 frames after loading
  with no input, on the instruction clock and on the wall clock; and the
  load time, from the map command to the first frame, for `m1_austria01`
  and the largest map, `m7_island03`, with native code for the blocks and
  without.
- **Three capability profiles:** Reluva's Direct3D 8 as it is; no pixel
  shaders and no cube render targets; one texture at a time. The renderer
  logs which technique each material gets under each.
- **Recorded:** guest instructions a frame, by module; millions of
  instructions a second; native milliseconds a frame for vertex shading
  and for drawing; draws run on the processor for pixel shaders and cube
  maps; the worst frame; sound underruns; every Direct3D 8 call refused or
  ending the run.
- **The budget:** at 30 frames a second and about 300 million
  instructions a second, about 10 million guest instructions a frame.
- **A go:** on both maps under one profile, at least 30 frames a second
  at 640×480 on both clocks, the worst frame under 50 ms, no underruns,
  and loads under a limit set beforehand (30 seconds proposed).
- **A no-go:** under 15 frames a second on either map under every
  profile, after the cheap remedies.
- **Between the two:** the remedy the profile names, then measured again.
  Where the time goes picks it: Reluva's own Direct3D 8 (the profile,
  draw threads, the GPU, vertex shaders on the draw threads, the GPU's
  pixel shading), the renderer's own code (native stand-ins for its hot
  routines, matched by their bytes), the engine's code (native code for
  the blocks, then the native engine), the game DLLs' (native code for
  the blocks only), or the sound threads (a native `Audio.dll` first).

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-25 | **Hosted, with Reluva as the launcher** (approach A), agreed with the maintainer: every game DLL runs in the x86 emulator, as shipped, and Reluva's native code does what `Bond.exe` does. A native engine with the game DLLs hosted (approach B) is a separate plan, taken only if the gate shows the engine's own code is the cost. A whole native rewrite (approach C) isn't taken | The game then behaves as shipped by construction: its rules, AI, missions, gadgets, menus, saves and network protocol. What Reluva lacks for it is small, and shared code other engines gain from. `game.dll` and `client.dll`, about 1.6 MB of code, needn't be understood beyond their interfaces. A native engine would have to match 146 engine functions for `game.dll` alone, from their call sites; it wouldn't help if the cost is in the game DLLs. `game.dll` is plain code that runs as it is, and it descends from code a clean rewrite couldn't use |
| 2026-12-25 | **The order of the phases,** agreed with the maintainer: the archive alone before the spike, the spike and its gate before the launcher's part, and the data viewer, the map reader and the models after the gate | The hosted game reads its own data, so Reluva's readers are needed only for Verify Game Files, the viewer and the tests. Speed, the launcher's part and the movies are the unknowns, hardest first, so they're settled before work that rests on them |
| 2026-12-25 | **The gate is numbers** (agreed with the maintainer), fixed in [The gate](#the-gate) before anything is measured, and a failing gate's remedy is chosen from the measured profile | So the go or no-go doesn't move with the results, and the remedy goes where the time goes |
| 2026-12-25 | **`Bond.exe`,** agreed with the maintainer "as long as the encryption is not broken to get anything": only its PE headers, its resource section (the icon) and the strings and data tables of its unencrypted `.rdata` (file offsets 0x14000–0x19000) are read, and its import table, which lies in `stxt371` and is read there only as far as its descriptors, thunks and names; nothing else of `stxt371` and nothing of `stxt774`. Its `.text` (file offsets 0x1000–0x14000), its `.data` and its overlay are never read, and nothing of it is dumped, disassembled, decrypted or run. Nor is it hashed, whole or in part: a signature's first 5,000 bytes would reach into its `.text`, so only its name and size are recorded. Reluva's icon reader (`decodeGameIcon`, `src/gui/game_icon.cpp`) loads the file and parses only its headers, its section table and its resource tree, and the icon that tree points to, which lies in `.rsrc`. SafeDisc's other files (`Secdrv.sys`, `DrvMgt.dll`, `00000000.016`, `00000000.256`, the discs' `.TMP` files) are known by name, size and hash alone. No survey script reads `Bond.exe` beyond those parts or hashes it, detection doesn't open it, and no list of its strings is committed. A fact resting on `.rdata` is marked so, and confirmed from the callee's side where it can be | SafeDisc encrypts the launcher's code: reading it would mean getting round the protection. Its plain parts, the data and what the DLLs need from their caller are enough, as for Birth of the Federation's `trek.exe` ([botf](../botf/PLAN.md#decisions)) |
| 2026-12-25 | **The launcher's part,** agreed with the maintainer on the same condition, that no encryption is broken to get anything: it is written from what engine.dll, GUI.dll and RenderD3D.dll need from their caller, the data, and recordings of the original. Starting the unprotected DLLs without `Bond.exe`, decrypting nothing of it, is taken as not getting round SafeDisc; that is the maintainer's reading, not legal advice. Reluva has no SafeDisc, no CD check and no CD 2 prompt ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#by-choice)) | Elite Force's precedent: Reluva replaces its program and hosts its game DLLs; LEGO Alpha Team's host answers its CD check. Birth of the Federation's notes call it a legal question each contributor settles where they live |
| 2026-12-25 | **The CD key,** agreed with the maintainer: the player must enter a valid CD key, their own copy's, in a Reluva option, and Reluva passes the engine only the key the player enters. It never makes one up, ships or shares one, or works around the key check: neither the engine's key handling nor a server's check of it is changed. Without a key, network play isn't offered, and the reason is stated. Reluva doesn't judge whether a key is valid, as that would need the key algorithm; the engine and the servers check keys. The key is kept in the save folder alone, and never logged, shown, recorded or committed; tests use an obviously fake key or none. Play against original copies is promised only once it's been tried with a real key. A random identity per install was proposed and not taken | The key is the player's proof of their copy: a made-up one, random or not, would be a forged key. Without one there's nothing to pass, so network play waits for it rather than resting on what the engine does with an empty key ([UNCONFIRMED.md](UNCONFIRMED.md#read-from-the-code-not-seen-running)) |
| 2026-12-31 | **The CD key in single player,** set by the maintainer: as in the original, every game needs the key, single player too. The player enters their own key once, in a Reluva option, and Reluva passes it to the engine at every start, as the original's launcher does with the key its install took. Without one the game doesn't start, and the reason is stated. Everything else in the CD key row stands, and tests still use an obviously fake key | The engine's own server checks the key on every connection, the local player's in single player included ([research/launcher.md](research/launcher.md#what-running-showed)); the original's player typed it once, when installing, into EA's own program, and never saw it again *(inferred)* |
| 2026-12-25 | **Releases:** a no-CD, cracked or third-party `Bond.exe`, the unofficial 5.9x patch and the rebuilt binaries of community sites are never used. Research, recorded checksums and tests use only the retail 1.0 files, the official 1.1 patch and the official demo. An unknown release is run as the player's own copy, with no claim, and its modules aren't read. An official program (1.1's dedicated server, the demo's launcher) is read like the plain modules only if its section table shows no SafeDisc sections and its code is plain, else as `Bond.exe` is; it's supplied by the maintainer or fetched from a named mirror, with its address, size and MD5 recorded, and unpacked with Reluva's Wise reader in a scratch folder. Installers are never run | Such files are others' changes to the program, not the game as it was sold, as with Birth of the Federation's unofficial patch |
| 2026-12-25 | **The Half-Life SDK** isn't read, and nothing remembered of it is used: not its headers, names, structure layouts or the order of its tables' slots. Code that carries it is ruled out too: Xash3D (the original and FWGS's), hlsdk-portable and the SDK's other ports, PrimeXT, OpenAG, nightfire-open and Afterburner's code, ReHLDS, and any write-up that copies out its headers. Names come from the modules' exports, run-time type information and strings, or are Reluva's own. Each slot's meaning comes from its call sites, with the address recorded, as for Elite Force. The models' header layout recalled from the SDK was dropped, and names recalled from Quake are cited or replaced | `game.dll` descends from the SDK's game code (its exports carry the SDK's class names), and the SDK's licence covers Half-Life mods only ([CONTRIBUTING.md](../../../CONTRIBUTING.md)) |
| 2026-12-25 | **Quake:** id's own GPL releases of Quake and Quake II may be read as documentation of the engine's lineage, and are never copied; a name taken from them is cited | id published them under the GPL; read as documentation they copy nothing into Reluva, and a cited name says where it came from |
| 2026-12-25 | **Format write-ups** are read as guides, with each one's licence and its commit or date recorded ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources)); every fact is checked against the code or against every retail file, and the code wins. For the maps: the Afterburner wiki's BSP version 42 page (no licence stated, so nothing of it is copied, its record listings included), JBN BSP Lump Tools (GPL-2.0), LibBSP and bsp-decompiler (CC0), and bsp_tool (GPL-3.0, its disagreements dropped until its code has been read directly), all allowed guides so far seen only as summaries; and Wikipedia's old "BSP (file format)" article (CC BY-SA 3.0), for one fact. For `.mds`: the iso9660-forensic crate's comments (version 0.4.0, MIT), which restate libmirage's `image-mds` (GPL-2.0-or-later); libmirage and Aaru may be read the same way, but weren't read directly. The Valve Developer Community's prose pages only. For the `.lwv` lip-sync sounds: Microsoft's LISET documentation (CC BY 4.0) | They're public documentation of the formats ([CONTRIBUTING.md](../../../CONTRIBUTING.md)); checking each fact keeps their mistakes and their code out |
| 2026-12-25 | **The stand-ins** (DirectShow, Direct3D 8, DirectSound 8, Winsock, OLEAUT32) are written from Microsoft's documentation and SDK headers, and from what the game's own code does ([graphics-audio-plan.md](../../graphics-audio-plan.md)); nothing comes from Wine, ReactOS, dgVoodoo or the DirectShow samples' base classes. RenderD3D.dll's own linked copy of those base classes runs as it is | Those projects' code can't be copied into Reluva's; the documentation and the game's own use are enough |
| 2026-12-25 | **Privacy and the game's content:** nothing of the game is committed. The repository never names the maintainer's account, install dates, storage or file names: it says "a retail 1.0 install", "an image of disc 1" and "disc 2's image". `INSTALL.LOG` is never quoted | The installer's log names the account that installed the game; the game's files, text and code stay in the player's copy |
| 2026-12-25 | **Research notes** may hold notes in our own words, addresses, offsets, sizes, counts and hashes, the standard's confidence words, and program strings quoted only to identify the code that uses them. They may not hold disassembly or byte dumps, lists of strings or console variables, the maps' entity data, the contents of menu scripts, titles, sentences or configs, anything of `Bond.exe` beyond its size and cited facts from its headers, imports, resources and `.rdata`, the installer's log, dates or paths from the install, the maintainer's storage, or scratch paths. Survey scripts are committed in a folder of their own in `tools/`, as `tools/botf-re/` is; their outputs aren't | The notes are where the pages' facts come from, so they must be fit to publish: the game's text and code aren't ours to publish |
| 2026-12-25 | **Confidence words:** a fact found as a string or constant, its use not followed, is *inferred*; one whose use was read is *from the code*. Nothing is "seen, not traced", and [UNCONFIRMED.md](UNCONFIRMED.md)'s heading for it stays empty until recordings of the original exist | Nothing has been run: the standard's "seen" means seen running ([DOCUMENTATION_STANDARD.md](../../DOCUMENTATION_STANDARD.md#sources-and-confidence)) |
| 2026-12-30 | **The spike's time box,** set by the maintainer: after every module loads, the level step gets three attempts to draw a frame of `m1_austria01`. If the third still can't, the spike stops, and what blocked it is recorded before anything else is decided | The plan left the box to be fixed when Phase 3 started; it is fixed before the spike's first step, so, like the gate, it doesn't move with the results |

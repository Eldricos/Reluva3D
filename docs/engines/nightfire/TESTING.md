# James Bond 007: Nightfire: testing

## Automated checks

### Unit tests

`tests/engines/nightfire/unit/`, a file per topic, each a suite
`nightfire.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `nightfire.unit.archive` | The game's archive, on archives built in the test: a two-level tree with a stored file, a compressed one (a zlib stream of two stored deflate blocks) and an empty folder, every file read back, with its offset, the folders, the depth and the directory's digest; names in any case, with `/` or `\` between folders, folders not taken for files; refused with the reason given: a bad header, a file too short for one, a byte of a name changed (the digest), a trailer not giving 16, cut short in the data and in the directory, a name running past the end of the file and into the trailer, a name over 255 characters, a stored file's sizes differing, stored sizes not filling the data, a wrong name pool, a compressed flag of 2, an unpacked size deflate can't reach, a folder without a name, names `..` and with a `\`, folders nested 33 deep (32 opens); opened but its compressed file refused, named: a bad zlib header, a changed byte (the Adler-32), a reserved block type, an unpacked size one more and one less than the stream's; the game's files from an install (`Bond/Assets.007` in capitals), a loose file winning over the archive's of the same name in another case, the archive's own and a loose one alone read, the archive itself among the loose files, the loose files alone without the archive, and a damaged archive or no `bond` folder failing with nothing left open; and 300 damaged copies refused or read without harm |
| `nightfire.unit.blocks` | The native block fits, on made-up blocks and tables: other steps and other colours left to the routine; one alpha, its ends met and the fit stopped before a pass, its instructions counted by the routine's stretches, the x87 stack as it was and the last compare's codes left; a compare with a NaN unordered; half 0 and half 1 fitted at once; six steps leaving 0 and 1 to their own, the ends as they start; a spread of alphas in 6 and 8 steps, at 53 bits and 24, the ends' bits and the instructions as the fits work them out; one colour, the box with no size; black and white along the box's diagonal, the last colour at the last step; red against green along the other, the green ends swapped; a spread of colours in 3 and 4, at 53 bits and 24, likewise; and code other than the renderer's, at a moved base, left as it is in each mode |
| `nightfire.unit.detection` | Recognising the game's releases: the engine registered; nothing in an empty folder; the four key files with made-up contents found as an unknown release, not as 1.0; nothing found with any one of the four left out, `Bond.exe` there; nothing found a folder down, or with `bond/`'s files laid out at the top; names in any letter case, folders' too; its icon candidates, `Bond.exe` then `engine.dll`, and none for another game |
| `nightfire.unit.gate` | The gate's sums, on made-up measurements: percentiles by the nearest rank, of values out of order, the smallest at 0 and the largest at 1, fractions outside them taken to them, 0 of none, a single value at every rank; `-mode`'s sizes, 1 to 4096 by 1 to 4096, refused with a side missing, 0, over 4096, a letter, a sign, a leading 0, a capital X, a third side or nothing; the capability profiles and the draw threads by name, both ways, and unknown ones refused; the report's text whole: the run's settings, the load on both clocks, the window's frames a second and instructions, the frames' size, the percentiles and worst, each part of the split a frame from the window's first snapshot to its last, the draw threads and mixing, the draws, the underruns and stale blocks, the instructions a frame by module, a module that ran none left out; without sound, underruns not counted; a GPU asked for and not found said so, and not when it was; the refusals by name, and none; the techniques most first, ties by name |
| `nightfire.unit.host` | The host, on made-up DLLs (the emulator's test DLL at the bases the game's modules ask for): the placement rule, the first room at or above a base in 64 KB steps, a base off a boundary taken to the next, no room before the end; the launcher's seven modules mapped in its order, `engine.dll` at 0x43000000, `RenderD3D.dll` moved past its image to 0x44bb0000, the three that share 0x10000000 with `Platform.dll` one after another from 0x10010000, `GUI.dll` at its own base, in a 2 GiB space; the start stopping, as the made-up `Platform.dll` has no memory bank, before the renderer, a map asked for or any frame, with the engine's heap at 0x20000000; a module missing from the install refused, naming it; the CD key: one of 1 to 255 characters with no blank at either end taken, an empty one, a blank one, one of 256 and one with a blank at an end not, and the game not started without one, saying why, before any instruction runs; the registry's region, `EN` as text, and the six display values as DWORDs, the size given, vertical sync off from Reluva's setting and on without it, a desktop with room for the window, and the region read as the engine reads it; files written to the install's `bond/`, the current folder and the drive's root, and to the per-user folder, all in the save folder and none in the install, the current folder the drive's root, an install's file read in another letter case, and a copy written over it read back first, the install's own unchanged; Winsock started as the engine starts it (version 1.1), a socket made, bound and set not to block, a datagram sent and lost, nothing to receive, the machine's own name found at 127.0.0.1 and another name not, a connection refused, the sockets closed and Winsock stopped; and the offline network itself: a port taken, an address no interface has, a port given for port 0, the bytes lost counted, a closed socket refused; measuring: nothing measured unless asked, the split empty and the snapshot's instructions the host's; asked, with the sound, native code for the blocks off, one texture and one thread, Direct3D's measures there and the DllMains' time the program's code's, no underruns and no map's command |
| `nightfire.unit.import` | Import Game from an install (the files kept and left out, the readme kept, the copy recognised again); with a copy of CD 2's files; with an image of CD 2 built in the test, with 8.3 names in its primary tree and the long ones in its Joliet tree, as the disc has (its movies taken by their long names, its bytes read off it, an install's own spelling of its movies folder kept, the image given as the file); an install named `Nightfire` beside CD 2's image; CD 2 alone incomplete, then completed by the install; a copy of CD 1's files, from it and from the folder it's in (only its `Nightfire/` and the readme planned, not the setup, `Support/`'s other files, the autorun and SafeDisc files or any other folder; the mission movies noted; the copy recognised again, with its readme); an image of CD 1 built the same way, as the file and beside CD 2's (the same taken off it); an image shaped like CD 1's but without `engine.dll` taken for neither CD, so its front-end movie isn't planned beside an install; CD 1 and CD 2 together complete; CD 1 and its image each added to CD 2's plan, and CD 2 to CD 1's, and either added twice refused; a copy of CD 2's own `Nightfire`, `Nightfire/bond` or `Nightfire/bond/movies` folder, in any letter case, and the last also with a trailing separator, taken for CD 2, alone and added to an install's plan, but not another folder of CD 2's copy, a `bond` folder at its top among them, nor another folder's `bond/movies`; the release the first part's, an install added to CD 1's plan leaving it as it was; the notes claiming no more than the plan holds (a disc's movies folder with no mission movie not said to hold CD 2's, and a plan with `engine.dll` but nothing of `bond/` saying the game's `bond` folder couldn't be read); unrelated folders and a part added twice refused; an `.mds` and `.mdf` pair not taken; Missing Content with none, one (said in the singular, as in the plan's note) and all of the mission movies missing; a path that isn't there, beside an install or inside it, planned as nothing, and refused when added to CD 2's plan, and CD 2's own `Nightfire` folder named in another case planned as nothing where the file system tells cases apart; the readme in an added and an imported install; the files the import leaves out |

### The basic engine test

`nightfire.engine` (`tests/engines/nightfire/engine.cpp`), without the
game's files, on a small install of its own, the four key files with
made-up contents, the archive a whole one of two made-up files, one of
them compressed:

- **play through:** the install recognised as an unknown release, against
  its record (`data/engine-record.txt`);
- **verify game files:** Verify Game Files passes on that install; fails
  without `engine.dll` and with the archive overwritten, naming both but
  not `bond/dlls/game.dll`; and, on another copy with a byte of the
  archive's compressed file changed, names that file;
- **cd key:** the engine's one option, *CD Key*, typed in and secret;
  Run refusing to start with no key, an empty one or one starting with a
  blank, saying why, and starting with an obviously made-up one.

### The launcher's shared tests

`gui.unit.library_maintenance` lists Nightfire with every other game, so
it checks, without the game's files: its details record and its
known-differences page, its name with no files, its icon candidates, as
relative paths, the readme under Manual and Documents, its own controls
as *Not reviewed*, and a reason given for each of Continue Game, pausing
by hand and the frame cap.

### The game-files test

`tests/engines/nightfire/gamedata.cmake`, on a retail install: set
`RELUVA_NIGHTFIRE` to the folder it was installed to, the one holding
`engine.dll` and `bond/`, and run `ctest -L gamedata -R nightfire`.
Without it the steps are skipped. Each step's record, in
`tests/engines/nightfire/data/gamedata/<release>/`, holds only counts
and checksums; so far `english-1.0`, a retail 1.0 install's, made on
Linux.

| Step | What it checks |
|---|---|
| `nightfire.gamedata.release` | The install recognised as the 1.0 release (`reluva-tool detect`) |
| `nightfire.gamedata.archive` | Every file in `bond/assets.007` read and inflated (`reluva-tool nightfire archive-check`): the directory's MD5, as the trailer has it, the 126 folders, 4 deep, the 8,395 files, the 916,139,456 bytes they unpack to and the 2,888 compressed, and a checksum of the output, its counts by extension among them, and one of every file's contents |
| `nightfire.gamedata.host` | The game's modules loaded, the renderer opened and the engine started in the x86 emulator (`reluva-tool nightfire host`), on an instruction clock, 100,000 to the millisecond, with a save folder made afresh and an obviously made-up CD key: the 14 modules and their bases, in order, the launcher's seven and those the engine loads, where it stopped as a short code (`started`), and the instructions run, in all and a checksum of them by module ([systems/hosting.md](systems/hosting.md#in-reluva)) |
| `nightfire.gamedata.level` | The same, then `m1_austria01` started and 80 frames run with no input (`-map m1_austria01 -frames 80`), the last 22 the level drawn: the 15 modules, `game.dll` among them, the stop (`frames`), the frames presented and the engine's frames, those of one colour (19, black, as the level fades in), a checksum of the presented frames' pixels, the same each run, and the instructions, in all and by module |

A record that differs fails the step; if the change is meant, run it
again with `RELUVA_GAMEDATA_UPDATE=1` and review the record's diff.

### What the automated checks don't cover

- The game itself beyond its first frames: the level step checks a
  frame's checksum, not what's in it; only looking at the frames says
  it's the level ([Attempt 2](#attempt-2)).
- The *CD Key* setting as the launcher shows it: typed in hidden, its
  value never shown; only the report's leaving it out is tested
  (`gui.unit.library_maintenance`).
- Winsock's use in the game: only the unit test checks the network of
  none; the game-files steps start it but check only their counts.
- What the host gives that only a joined game reaches: the movie's skip
  and the GUI's video textures' maker; a mutant taking the latter away
  passes both steps.
- The archive's files, beyond being whole: what's in them isn't read
  yet.
- The launcher's panels as a player sees them, with a real install:
  Missing Content's line, Manual and Documents, the icon.
- Importing from the discs' own images, rather than ones built in the
  test, and from a real install: checked by hand
  ([Last checked](#last-checked)).

## A playthrough by hand

With a retail install, both CDs or their images:

1. Add the folder the game was installed to: it's listed as James Bond
   007: Nightfire, version 1.0, English, with `Bond.exe`'s icon.
2. Its details: compatibility *Detection only*, no Missing Content for a
   full install; Manual and Documents offers Readme, which opens.
3. Verify Game Files passes, in a few seconds, as it reads every file in
   `bond/assets.007`. With `bond/dlls/game.dll` moved away, it fails and
   names it; put it back.
4. Import Game from the install's folder: the plan leaves out SafeDisc's
   files, `UNWISE.EXE`, `INSTALL.LOG` and `EA Support/` but its readme.
   The imported copy is listed as the 1.0 release.
5. A copy of the install with its mission movies taken out: Missing
   Content says all 35 are missing. Import it with CD 2 added (*Add
   CD 2...*, its files or an `.iso` of it): the imported copy has them,
   and no Missing Content.
6. Import Game from CD 1 (its files or an `.iso` of it): the plan is
   CD 1's `Nightfire/` and the readme alone, noting the mission movies;
   add CD 2 and import. The imported copy is listed as the 1.0 release,
   with `engine.dll`'s icon, Readme under Manual and Documents, and no
   Missing Content.
7. Run: an empty screen; Escape returns to the launcher.
8. `reluva-tool nightfire host <the install> -count`: the launcher's
   seven modules at the bases in
   [systems/hosting.md](systems/hosting.md#the-memory-layout), then
   `client.dll`, `Audio.dll` and its filters, and a stop once started;
   the install unchanged. Without `-cdkey`, it stops at once, saying the
   game needs the player's CD key. With `-cdkey` and an obviously
   made-up key, `-map m1_austria01 -frames 80 -shots <folder>`:
   `game.dll` too, the loading screen, black frames, then from the 59th
   frame the level, the castle in the snow, the pistol and the HUD (see
   [Attempt 2](#attempt-2)).

### How to run the gate

`reluva-tool nightfire host` measures what [the gate](PLAN.md#the-gate)
records. Its `-gate` runs the whole set and ends with a summary; each
part can also be run alone with the options below. Nothing in its
output names the install's folder (it's "the install") or shows the CD
key.

**On Windows, with the Clang preset:** in the **x64 Native Tools Command
Prompt for VS 2022**, with **C++ Clang Compiler for Windows** and
**MSBuild support for LLVM (clang-cl) toolset** installed (Visual
Studio Installer, *Individual components*), in a clone of the
repository:

```bat
git fetch
git checkout engine/nightfire-spike
git pull
cmake --preset x64-clang-release
cmake --build out\build\x64-clang-release --target reluva-tool
out\build\x64-clang-release\reluva-tool.exe nightfire host "<the install>" -save "%TEMP%\nightfire-gate" -cdkey AAAAAAAAAAAAAAAAAAAA -gate > gate.txt
```

The preset builds with Ninja, which the prompt has on its path, into
`out\build\x64-clang-release`. For Visual Studio's own compiler, the
same with `x64-release` in place of `x64-clang-release`. `<the install>`
is the folder holding `Bond.exe`, which isn't opened. The save folder
takes everything the game writes; delete it to start afresh. The whole
set took about 13 minutes in a container, so less on the reference
machine; `gate.txt` is what to send back.

What `-gate` runs, each with sound on and 300 frames measured with no
input (`m1_austria01` from its 41st frame, `m4_infiltrate05` from its
200th, where each level is drawn):

1. both maps under each of the three capability profiles, at 640 by
   480, the draw threads Reluva's default;
2. both at 1024 by 768;
3. both with the triangles drawn on the GPU (`-draw gpu`), where there's
   one;
4. the load times of `m1_austria01` and `m7_island03`: with native code
   for the blocks and the renderer's block fits native, with its own
   block fits run (`-texture-blocks emulated`), and without native code
   for the blocks.

Each of the scenes lists its 5 slowest frames (`-slowest 5`).

**Optional: whether the autosave's closes are Windows Defender's.** The
`m4_infiltrate05` runs autosave; on the reference machine its closes took
7 to 53 ms, perhaps Defender looking at what was written, unconfirmed
*(inferred)*. To tell, once: add the save folder (`%TEMP%\nightfire-gate`)
to Defender's exclusions (Windows Security, *Virus & threat protection*,
*Manage settings*, *Exclusions*), run the `m4_infiltrate05` scene alone
with `-closes inline` and then without it, and remove the exclusion
straight after. If the closes take a millisecond or less excluded, they
were the scanner's:

```bat
out\build\x64-clang-release\reluva-tool.exe nightfire host "<the install>" -save "%TEMP%\nightfire-gate" -cdkey AAAAAAAAAAAAAAAAAAAA -map m4_infiltrate05 -frames 500 -from 200 -sound -slowest 5 -closes inline > closes.txt
```

The options, for a run of one's own (`-map`, `-frames`, `-from` and
`-cdkey` as before):

| Option | What it does |
|---|---|
| `-measure` | Measures the frames from `-from` (or from the first frame drawn), without changing the usual output's lines: the frames' times, median, 95th and 99th percentiles and worst, in ms; each frame's wall clock split by where it went (below); the draw threads' time; the draws, and those only the processor draws, with a pixel shader, from a cube and into one; the underruns; the instructions a frame by module; and every DirectX method refused, or ending the run, by its result, with how often |
| `-mode WxH` | The display's size, as Reluva's settings give it to the engine; 640x480 without it |
| `-caps all\|no-pixel-shaders\|one-texture` | Direct3D 8's capability profile ([directx.md](../../common/x86/directx.md)) |
| `-draw one\|auto\|gpu` | Where the triangles are drawn: on the game's thread, on the draw threads (Reluva's default), or on the GPU, falling back to the draw threads where there's none (the report says so) |
| `-present-now` | Each `Present` shows its own frame, waiting for its drawing. Without it, on the wall clock, each shows the frame before, as a player would have them, and the report's first line says so; on the instruction clock (`-clock`) each shows its own, as the checksums need |
| `-interpret` | Native code for the x86 blocks off |
| `-closes behind\|inline` | Files written closed on a thread of their own, the game's thread waiting only where it moves, removes or writes one still being closed (the default on Windows, on the wall clock), or on the game's thread (the default elsewhere, and on the instruction clock; [windows.md](../../common/x86/windows.md)); `-slowest` says, in a frame, how many were closed so and how long the game waited for them |
| `-vorbis native\|emulated` | The music decoded by Reluva (the default on the wall clock) or by the game's `vorbisfile.dll` (the default on the instruction clock; [systems/hosting.md](systems/hosting.md#in-reluva)) |
| `-texture-blocks native\|emulated\|compare` | `RenderD3D.dll`'s block fits as it compresses its textures: natively (the default but on Windows), its own routines run (Windows' default, where they're faster), or both, each call checked ([research/texture-blocks.md](research/texture-blocks.md)) |
| `-sound` | The sound card's output mixed and taken every 10 ms, at real time, as a device would take it, nothing heard; underruns counted. Not with `-clock`, whose time isn't real |
| `-techniques` | With `-measure`, every draw of the run, the loading screen's too, by how it was made, by Direct3D 8's states |
| `-slowest N` | With `-measure`, the window's N slowest frames, the slowest first: each one's number and time, where its wall clock went (the parts of 1 ms or more, and the 6 other stand-ins that took the most, 0.5 ms or more, by name), the draw threads' time, its draws, and its guest instructions, by the modules with a tenth of them or more |
| `-load` | Ends at the first frame drawn, after the map's command, and gives the load's time on both clocks; where its wall clock went, by part and by the 8 other stand-ins that took the most (0.05 seconds or more); what the file stand-ins asked of the host's file system; the block fits stood in for; the native calls; and how long a read of the steady clock takes, which a timed native call makes twice |
| `-gate` | The whole set above |

- **The wall clock's split** (`x86::TimeSplit`,
  [cpu.md](../../common/x86/cpu.md)), in ms a frame: the host's own; the
  program's code; the other stand-ins, with the 8 that took the most
  by name (0.05 ms a frame or more); Direct3D: vertices (transformed,
  lit or shaded on the processor), drawing (draws set up, queued or
  drawn on the game's thread), waiting for the draw threads, presenting,
  and the rest of its methods; sound (DirectSound's methods); and every
  thread waiting. The draw threads' own time, added up over them, is
  beside it, as they run alongside.
- **The first frame drawn** is the first, after the map's command, with
  a draw through a vertex shader: the loading screen draws only with
  FVFs, the level's world with vertex shaders. In `m1_austria01` that's
  its 41st frame, in `m4_infiltrate05` its 39th, in `m7_island03` its
  48th. `m1_austria01`'s frames at 1024 by 768 were looked at, and are
  the level at that size.
- **Techniques by material can't be listed:** the gate asks for the
  technique each material gets, but materials are `RenderD3D.dll`'s own
  objects, which Direct3D 8 never sees, and the renderer logs nothing of
  them. Reading them out of its memory would need its structures
  followed, which they aren't. What `-techniques` lists is what the
  materials become: each draw by its FVF or vertex shader and its pixel
  shader or texture stages, under each profile.
- **Sound** is mixed as a device would take it, but not played: the
  container has no output, and a run heard would be the same work. An
  underrun is a stale block heard of a buffer the game streams into
  ([dsound.md](../../common/x86/dsound.md)).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English 1.0 | Linux | Detection on a retail 1.0 install: `reluva --hash` gave the four files' signatures in detection, and `reluva --detect` found the 1.0 release, opening only those four files; nothing was found in disc 2's files or in the folder the install is in |
| 2026-12-25 | English 1.0 | Linux | The library's details on a retail 1.0 install, through Reluva's own code: the name with version 1.0 and English; Verify Game Files passing on it, and failing on disc 2's files and an empty folder, naming the four files; the icon read from `Bond.exe` (32×32) and from `engine.dll` (48×48) |
| 2026-12-25 | English 1.0 | Linux | Import planned from a retail 1.0 install, alone and with its mission movies taken out, then with disc 2's files and with its image read as an `.iso`: SafeDisc's, Wise's and EA's files left out but the readme, the 35 movies added, byte for byte from the image; Missing Content and the readme on both installs |
| 2026-12-25 | English 1.0 | Linux | Import planned from a copy of disc 1's files and from an image of it read as an `.iso`, each as the 1.0 release: alone, 76 files (the 75 of its `Nightfire/` and the readme) with the mission movies noted; with disc 2's files or its image, 111, the 35 movies added; disc 2 alone with disc 1 added, the same 111; disc 1 added again, and to the install's plan, refused as copied already |
| 2026-12-25 | English 1.0 | Linux | Import planned from inside a copy of disc 2's files, its `Nightfire/`, `Nightfire/bond/` and `Nightfire/bond/movies/`: alone, its 35 movies, with the note asking for CD 1 or the install; added to a copy of disc 1's files, the same 111 as from disc 2's top. From a path that isn't there, beside the install or inside it: nothing to import |
| 2026-12-30 | English 1.0 | Linux | The archive on a retail 1.0 install: `reluva-tool nightfire archive-check` read and inflated all 8,395 files, 916,139,456 bytes, in 126 folders 4 deep, every count by extension as in [research/archive.md](research/archive.md), and the directory's MD5 the trailer's; `archive-extract` wrote every file as the survey script had, byte for byte; no loose file in its `bond/` sharing a name with an archived one; Verify Game Files passing on it; and the game-files test's two steps made and then passing against their records |
| 2026-12-31 | English 1.0 | Linux | The host on a retail 1.0 install: `reluva-tool nightfire host` loaded the seven modules the launcher loads, at the bases in [systems/hosting.md](systems/hosting.md#the-memory-layout), ran each DllMain, the memory bank's and the GUI's start, `Sys_EngineAPI` and the engine's start, which opened `bond/assets.007` and made the per-user folder in the save folder, and stopped at the renderer's slot 0x1c, after 205,757,623 instructions on the instruction clock, the same three times; without the memory bank, the first allocation failed with 0x4303000c and stopped at `Platform.dll`'s breakpoint; and the game-files test's `host` step made and then passing against its record |
| 2026-12-31 | English 1.0 | Linux | The gate's measurements in a container ([The gate's measurements in a container](#the-gates-measurements-in-a-container)): `reluva-tool nightfire host -gate`, the 14 runs to their end; `m1_austria01`'s frames at 1024 by 768 looked at; the `host` and `level` steps passing against their records, unchanged |
| 2027-01-02 | English 1.0 | Linux | The gate's fifth round of remedies in a container ([round 5](#the-gates-measurements-in-a-container-round-5)): the underruns reproduced with a late mixer and gone with the play position waiting for it, untested on Windows; the renderer's own block fits the default on Windows, the compares' `std::isnan` gone; `ReadFile` no longer having every block checked; `-gate`'s 16 runs with no underruns, `m1_austria01` 16.2 frames a second |
| 2027-01-02 | English 1.0 | Windows 10 | The gate's set after round 4 ([round 4](#the-gate-on-the-reference-machine-round-4)): `m1_austria01` 27.3 frames a second, `m4_infiltrate05` 54.8, and on the GPU 69.6, passing; the music's start 68 to 85 ms and the autosave's `CloseHandle` gone; the sound underrunning on the draw threads, 1 to 42 times a run; the loads faster with the renderer's own block fits, `m1_austria01` 24.24 seconds against 28.16 |
| 2027-01-02 | English 1.0 | Linux | The gate's fourth round of remedies in a container ([round 4](#the-gates-measurements-in-a-container-round-4)): the loads' regression on the reference machine not found, the block fits untimed and `-gate` loading both ways; the music decoded natively, all 49 of a retail 1.0 install's music files the same in format and length and within 1 in 32768 of the game's decoding, the music's start from 37 million instructions to 13; the autosave's closes off the game's thread on Windows, untested there; the frames' checksums on the instruction clock and the `level` step's record unchanged; `reluva-tool nightfire host -gate`, the 16 runs to their end, on a slower day |
| 2027-01-02 | English 1.0 | Windows 10 | The gate's set after round 3 ([round 3](#the-gate-on-the-reference-machine-round-3)): `m1_austria01` 28.0 frames a second, `m4_infiltrate05` 58.6, no underruns; the loads with native code for the blocks slower than round 2's, `m1_austria01` 27.35 seconds and `m7_island03` 42.17; the worst frames the music's start and the autosave's `CloseHandle` |
| 2027-01-01 | English 1.0 | Linux | The gate's third round of remedies in a container ([round 3](#the-gates-measurements-in-a-container-round-3)): the drives' questions to the file system cut, untested on Windows; the music's start found to be the game's own thread's work; `RenderD3D.dll`'s block fits run natively, every call of `m1_austria01`'s and `m7_island03`'s loads checked against the routines with `-texture-blocks compare`, the loads from 25.4 seconds to 21.1 and from 39.7 to 32.0; the frames' checksums on the instruction clock and the `level` step's record unchanged; `reluva-tool nightfire host -gate`, the 14 runs to their end, on a slower day |
| 2027-01-01 | English 1.0 | Windows 10 | The gate's set after round 2 ([round 2](#the-gate-on-the-reference-machine-round-2)): `m1_austria01` 27.9 frames a second, `m4_infiltrate05` 53.1, without pixel shaders 30.3 and 58.8; the worst frames the autosave's file calls and the music's start; `m7_island03`'s load 38.5 seconds |
| 2027-01-01 | English 1.0 | Linux | The gate's second round of remedies in a container ([round 2](#the-gates-measurements-in-a-container-round-2)): the worst frames' stand-ins named, folders' names kept; a windowed `Present` shown a `Present` late; on a software Vulkan device, vertex shaders on the draw threads for the GPU; the frames' checksums on the instruction clock and the `level` step's record unchanged; `reluva-tool nightfire host -gate`, the 14 runs to their end, `m1_austria01` 25.6 frames a second, `m4_infiltrate05` 50.1 |
| 2027-01-01 | English 1.0 | Linux | The gate's remedies in a container ([after the remedies](#the-gates-measurements-in-a-container-after-the-remedies)): vertices shaded on the draw threads, the frames' checksums on the instruction clock and the `level` step's record unchanged; `reluva-tool nightfire host -gate`, the 14 runs to their end; the slowest frames listed; the loads' hot code in `RenderD3D.dll` found by page |
| 2027-01-01 | English 1.0 | Windows 10 | The gate's set again after the remedies ([After the remedies](#the-gate-on-the-reference-machine-after-the-remedies)): `m1_austria01` 20.0 frames a second on the draw threads, 16.4 on the GPU; `m4_infiltrate05` 41.9 and 63.3; vertex shading moved to the draw threads, which the game's thread then waits for |
| 2027-01-01 | English 1.0 | Windows 10 | The gate's whole set on the reference machine ([The whole set](#the-gate-on-the-reference-machine-the-whole-set)): `reluva-tool nightfire host -gate`, 14 runs; `m4_infiltrate05` passing at 640×480, 47.5 frames a second; `m1_austria01` between a go and a no-go, 19.0, half its frame Reluva's vertex shading; the GPU runs fell back, the tool not setting up GPU compute |
| 2026-12-31 | English 1.0 | Windows 10 | The gate's first run on the reference machine ([The gate on the reference machine](#the-gate-on-the-reference-machine-a-first-run)): `reluva-tool nightfire host -count`, 300 frames each of `m1_austria01` from its 41st frame, 16.4 frames a second, and `m4_infiltrate05` from its 200th, 34.1, at 640 by 480 with the sound silent |
| 2026-12-31 | English 1.0 | Linux | Attempt 2 on a retail 1.0 install ([Attempt 2](#attempt-2)): with an obviously made-up CD key and the renderer given its draw lists, `reluva-tool nightfire host -map m1_austria01` drew the level from the 59th frame, and `m4_infiltrate05` from the 200th; 300 frames of each measured; the `host` and `level` steps made again and then passing against their records, the same each run |
| 2026-12-31 | English 1.0 | Linux | Attempt 1 on a retail 1.0 install ([Attempt 1](#attempt-1)): `reluva-tool nightfire host -map m1_austria01 -frames 300` opened the renderer, started the engine and the map's server, and presented 300 black frames, the local player turned away for want of a CD key; the `host` and `level` steps made and then passing against their records, the same each run |

### The spike's attempts

The level step's three attempts to draw a frame of `m1_austria01`
([PLAN.md](PLAN.md#phases)).

#### Attempt 1

2026-12-31, on a retail 1.0 install, in a Linux container, on the
instruction clock. **No frame drew.**

- **How far it got:** the renderer made its Direct3D 8 device in a 640
  by 480 window, the GUI and the engine started, `client.dll`,
  `Audio.dll` and its filters loaded, and `map m1_austria01`, given as
  console text, spawned the map's server, which loaded its world,
  entities, models, textures and sounds. Frames were presented, 300 and
  more, each cleared to black with no draw call. The game-files test's
  `level` step records 30.
- **The blocker:** the CD key. With none the engine sends an empty
  certificate, and its own server turns the local player away
  (engine.dll 0x430317c3, 0x43084390–0x43084474;
  [systems/hosting.md](systems/hosting.md#what-the-launcher-does)), so
  the game is never joined. The Decisions say Reluva passes only the
  key the player enters, and were made for network play. The
  maintainer has since decided that single player needs it too, as in
  the original ([PLAN.md](PLAN.md#decisions)).
- **Past it, still no frame:** in one diagnostic run, not committed, an
  obviously made-up key was passed: the local player was let in and
  signed on, and the server ran, but in 600 frames the renderer still
  made no draw call. That is attempt 2's to find: perhaps the menus the
  demo's launcher starts before its frame loop, which Reluva doesn't, or
  the window's activation, which Reluva never sends
  ([research/launcher.md](research/launcher.md#still-open)).
- **What it cost, only indicative:** loading the map to the first
  frames takes about 12.8 billion instructions, most in `RenderD3D.dll`
  converting textures and in `engine.dll`; about 18 seconds in all in
  the container. With the made-up key, frames 301 to 600, blank, took
  6.7 million instructions each, 3.7 million in `engine.dll` and 2.2
  million in `client.dll`, about 720 million instructions a second.
  As nothing was drawn, these aren't the gate's measurement
  ([PLAN.md](PLAN.md#the-gate)).

#### Attempt 2

2026-12-31, on a retail 1.0 install, in a Linux container, on the
instruction clock. **A frame of `m1_austria01` drew.**

- **First, the CD key,** as the maintainer decided: the player enters
  their own once, in Game Settings (*CD Key*, kept in Reluva's settings,
  typed in hidden, never shown, logged or put in a diagnostic report),
  and Reluva passes it at +0x48 at every start; without one the game
  isn't started, and the player is told why. The tests, the tool
  (`-cdkey`) and the game-files steps use an obviously made-up key of
  repeated letters. Nothing of how the key is checked was changed.
- **Why nothing was drawn:** not the key, nor the menus or the window's
  activation that attempt 1 suspected. Followed from the engine's frame
  to the renderer: once the player had joined, the engine, the client
  and the GUI gave the renderer about 230 things to draw each frame, and
  it refused every one, as it had been told to keep no draw lists. The
  demo's launcher tells it, through the renderer's virtual base, once the
  device is open (0x401b36–0x401b4b); Reluva now does the same, with 6
  lists ([systems/hosting.md](systems/hosting.md#the-renderers-draw-lists)).
- **What was seen** (frames saved outside the repository, looked at, not
  committed): the game's loading screen to the 39th frame; from the
  41st the player has joined and the level is drawn, black at first,
  and from the 59th it fades in: the castle at night in the
  snow, its lit windows and towers, the bridge, falling snow, the
  player's hands and pistol, the crosshair and the HUD, with the first
  objective's hint; `m4_infiltrate05`, from its 200th frame, a rooftop
  of glass under a night sky, with its objective shown. No input was
  given; movies are skipped and the sound is silent.
- **The gate's first measurement, only indicative:** this container,
  not the reference machine; a RelWithDebInfo build with native code for
  the x86 blocks, the draw threads Reluva's default, 640 by 480, sound
  silent, Reluva's Direct3D 8 as it is; 300 frames with no input, from
  the first frame the player had joined (`m1_austria01`'s 41st, its
  first 18 black as it fades in) and the first frame not black
  (`m4_infiltrate05`'s 200th)
  ([PLAN.md](PLAN.md#the-gate)):

  | | `m1_austria01` | `m4_infiltrate05` |
  |---|---|---|
  | Guest instructions a frame | 9.06 million | 2.09 million |
  | `engine.dll` | 4.53 million | 1.30 million |
  | `client.dll` | 1.86 million | 0.17 million |
  | The Vorbis DLLs | 1.41 million | 0.32 million |
  | `RenderD3D.dll` | 0.67 million | 0.08 million |
  | `Platform.dll` | 0.34 million | 0.14 million |
  | `game.dll` | 0.25 million | 0.08 million |
  | Frames a second, on the wall clock | 13.6 | 29.6 |
  | Guest instructions a second | 124 million | 62 million |
  | From the start to the first frame drawn | 14.1 billion instructions, 26 seconds | 12.2 billion instructions, 26 seconds |

  The wall clock's figures include Reluva's own drawing, in software,
  which these frames are mostly made of; how much isn't measured yet, as
  the tool has no profile of it, and nor are the worst frame, the other
  two capability profiles, or the sound.
- **Left for attempt 3, or for after the box:** the gate measured on the
  reference machine; the menus, input and sound
  ([PLAN.md](PLAN.md#phases)).

#### The gate on the reference machine, a first run

2026-12-31, on the maintainer's machine ([PLAN.md](PLAN.md#the-gate)):
a Release build of `engine/nightfire-spike` with Visual Studio's own
compiler, by the command prompt's steps in the
[README](../../../README.md#building), with native code for the x86
blocks; the draw threads Reluva's default, 640 by 480, sound silent,
Reluva's Direct3D 8 as it is, `-count` on, an obviously made-up CD key;
300 frames with no input, from the same frames as attempt 2's:

| | `m1_austria01` | `m4_infiltrate05` |
|---|---|---|
| Guest instructions a frame | 8.13 million | 2.30 million |
| `engine.dll` | 4.16 million | 1.38 million |
| `client.dll` | 1.80 million | 0.17 million |
| The Vorbis DLLs | 0.96 million | 0.45 million |
| `RenderD3D.dll` | 0.67 million | 0.08 million |
| `Platform.dll` | 0.34 million | 0.13 million |
| `game.dll` | 0.20 million | 0.09 million |
| The 300 frames, on the wall clock | 18.27 seconds, 16.4 frames a second | 8.79 seconds, 34.1 frames a second |
| Guest instructions a second | 134 million | 78 million |
| From the start to the 300 frames' end | 16.6 billion instructions | 12.9 billion instructions |

- **Against the gate:** `m4_infiltrate05` is over 30 frames a second;
  `m1_austria01`, at 16.4, is between a no-go (under 15) and a go, so by
  the gate the remedy its profile names comes next, and it is measured
  again. Both maps are within the budget's 10 million guest instructions
  a frame.
- **Where the time goes isn't known yet.** A frame of `m1_austria01`
  takes about 61 ms, of `m4_infiltrate05` about 29 ms; at the budget's
  300 million instructions a second their guest code would take about
  27 ms and 8 ms. Whether the rest is the emulator running slower than
  that, or Reluva's own drawing, the tool doesn't yet say.
- **Not measured yet,** of what the gate records: the native time a
  frame for vertex shading and drawing, the draws run on the processor,
  the worst frame, sound underruns (the sound was silent), 1024 by 768,
  the other two capability profiles, the load times (`m1_austria01`'s
  and `m7_island03`'s, with native code for the blocks and without),
  and a build with Clang, which the README calls the fastest.
  `reluva-tool nightfire host -gate` records them
  ([How to run the gate](#how-to-run-the-gate)).

#### The gate on the reference machine, the whole set

2027-01-01, on the maintainer's machine, `reluva-tool nightfire host
-gate` with an obviously made-up CD key
([How to run the gate](#how-to-run-the-gate)); native code for the x86
blocks on but where said, sound mixed at real time, 300 frames a map
from the same frames as before:

| Run | Frames a second | Median, 99th, worst (ms) | Underruns |
|---|---|---|---|
| `m1_austria01`, 640×480, all | 19.0 | 51.3, 83.1, 154.1 | 0 |
| `m4_infiltrate05`, 640×480, all | 47.5 | 20.0, 30.0, 35.1 | 0 |
| `m1_austria01`, no pixel shaders | 22.3 | 43.9, 72.6, 148.9 | 0 |
| `m4_infiltrate05`, no pixel shaders | 47.0 | 20.0, 32.4, 34.5 | 0 |
| `m1_austria01`, one texture | 21.2 | 45.6, 66.8, 193.7 | 1 |
| `m4_infiltrate05`, one texture | 25.3 | 38.2, 60.7, 62.5 | 0 |
| `m1_austria01`, 1024×768, all | 12.6 | 79.5, 106.9, 178.4 | 11 |
| `m4_infiltrate05`, 1024×768, all | 23.9 | 39.9, 58.0, 65.8 | 0 |

Loads, from the map command to the first frame drawn: `m1_austria01`
28.6 seconds (29.6 and 30.1 in other runs), 119.9 without native code
for the blocks; `m7_island03` 42.6 seconds, 182.5 without. The
`-draw gpu` runs fell back to the draw threads: the tool never set up
Reluva's GPU compute, as LEGO Island's and Need for Speed's tools do,
so it's the tool's fault, not the machine's, and those two runs are
the draw threads again.

- **Against the gate:** `m4_infiltrate05` passes at 640×480 under the
  first two profiles: over 30 frames a second, the worst frame under
  50 ms, no underruns. `m1_austria01` doesn't under any profile (19 to
  22 frames a second, worst frames near 150 ms), nor is it under 15, so
  it's between a go and a no-go, and the remedy its profile names comes
  next. The loads are over the proposed 30 seconds for `m7_island03`,
  and at it for `m1_austria01`.
- **Where `m1_austria01`'s 51 ms go** (640×480, all): 26.1 ms Reluva's
  vertex shading, 17.6 ms the game's code, 3.6 ms drawing, 1.9 ms
  waiting for the draw threads, 1.6 ms Direct3D's other methods. So
  vertex shading, done on the main thread, is half the frame; without
  pixel shaders it falls to 18.2 ms, as simpler vertex shaders are
  chosen. The game's code runs at about 440 million guest instructions
  a second, over the budget's 300 million: the emulator isn't the
  cost.
- **`m4_infiltrate05`'s 20 ms:** 11.3 ms waiting for the draw threads,
  5.1 ms the game's code, 2.7 ms vertex shading.
- **The underruns** come with the slow frames (11 at 1024×768): the
  game decodes its music in its own frames, in the Vorbis DLLs, so when
  a frame is long the stream isn't refilled in time *(inferred)*.
- **The loads** are about 13 billion guest instructions for
  `m1_austria01` and 21 billion for `m7_island03`, most in
  `RenderD3D.dll`'s converting of textures (in the container's run);
  without native code for the blocks they take four times as long.
- **The remedies this names,** in order: vertex shading off the main
  thread (on the draw threads, or the GPU's); the GPU's drawing, once
  the tool sets it up, for `m4_infiltrate05`'s waits and 1024×768; the
  worst frames, whose cause isn't known yet; then the loads, with
  native stand-ins for the renderer's texture conversion, matched by
  their bytes. Then the set measured again.

#### The gate's measurements in a container

2026-12-31, indicative only: a 4-thread Linux container, not the
reference machine, a Release build with GCC; `-gate`, with an obviously
made-up CD key, as [How to run the gate](#how-to-run-the-gate) says.
The set took 12 minutes 42 seconds. 300 frames each:

| Run | Frames a second | Median, 95th, 99th, worst (ms) | Guest instructions a frame |
|---|---|---|---|
| `m1_austria01`, 640×480, all | 13.5 | 72.3, 93.2, 107.0, 143.2 | 8.61 million |
| `m4_infiltrate05`, 640×480, all | 27.2 | 36.6, 45.5, 50.7, 58.4 | 2.53 million |
| `m1_austria01`, no pixel shaders | 15.5 | 64.1, 85.7, 92.2, 138.3 | 8.23 million |
| `m4_infiltrate05`, no pixel shaders | 26.9 | 36.8, 47.0, 53.8, 59.6 | 2.50 million |
| `m1_austria01`, one texture | 14.1 | 69.9, 92.3, 102.0, 133.9 | 8.58 million |
| `m4_infiltrate05`, one texture | 16.6 | 60.4, 74.5, 79.5, 85.5 | 3.41 million |
| `m1_austria01`, 1024×768, all | 8.1 | 123.5, 152.2, 159.1, 200.1 | 10.00 million |
| `m4_infiltrate05`, 1024×768, all | 15.5 | 61.7, 84.5, 94.2, 104.8 | 3.47 million |
| `m1_austria01`, `-draw gpu` | 14.0 | 69.1, 92.1, 103.6, 141.9 | 8.48 million |
| `m4_infiltrate05`, `-draw gpu` | 28.7 | 34.4, 46.1, 51.4, 53.9 | 2.41 million |

The split of a frame, in ms, at 640×480 under the first profile:

| Part | `m1_austria01` | `m4_infiltrate05` |
|---|---|---|
| The program's code | 22.1 | 8.3 |
| Vertices | 39.5 | 4.4 |
| Drawing, on the game's thread | 2.7 | 1.0 |
| Waiting for the draw threads | 6.2 | 21.3 |
| Presenting | 0.7 | 0.7 |
| Direct3D's other methods | 1.5 | 0.4 |
| Other stand-ins | 0.8 | 0.3 |
| The host | 0.5 | 0.5 |
| Sound's methods; every thread waiting | 0.0; 0.0 | 0.0; 0.0 |
| The draw threads, added up (beside the rest) | 148.5 | 89.7 |

- **Where the time goes, in the container:** in Reluva's Direct3D 8
  more than in the emulator. `m1_austria01`'s largest part is its
  vertices, shaded on the game's thread by Reluva's vertex shaders;
  `m4_infiltrate05`'s, waiting for the draw threads' triangles. The
  program's own code takes 22 ms and 8 ms, running at about 390 and 310
  million instructions a second while it runs, above the budget's 300.
  Without its pixel shaders `m1_austria01` gains 2 frames a second, its
  vertices 14 ms faster; with one texture `m4_infiltrate05` loses 11,
  its draws a frame from 32 to 47. At 1024×768 the waits for the draw
  threads grow seven-fold in `m1_austria01` and double in
  `m4_infiltrate05`.
- **Drawn only by the processor,** a frame: `m1_austria01` 8.5 draws
  with a pixel shader of 250; `m4_infiltrate05` 1 with a pixel shader
  and 1 from a cube texture, of 32; none into a cube. The container has
  no GPU, so `-draw gpu` drew on the draw threads, as its report says.
- **Load times,** from the map's command to the first frame drawn:
  `m1_austria01` 23.3 seconds with native code for the blocks and 75.2
  without (12.9 billion instructions); `m7_island03` 38.0 and 107.8
  (20.6 billion), the first frame drawn its 48th.
- **Sound:** no underruns, and no stale block heard, in any run. Its
  methods took under 0.01 ms a frame, the mixing about 0.1 ms.
- **Refused:** in every run, `IDirect3D8::CheckDeviceType` four times,
  with `D3DERR_NOTAVAILABLE` (0x8876086a), at the start; no method
  ended a run.
- **The draws, by Direct3D 8's states:** `m1_austria01`'s mostly FVF
  0x202 with two stages, and vertex shaders 7, 1 and 17 with one stage; one pixel shader, with
  vertex shader 7. `m4_infiltrate05`'s, vertex shaders 23 and 13 the
  most, its pixel shader 2 with vertex shader 11 from a cube texture.

#### The gate's measurements in a container, after the remedies

2027-01-01, indicative only: the same 4-thread Linux container as
[before](#the-gates-measurements-in-a-container), a build with GCC and
debugging information; an obviously made-up CD key; 300 frames with no
input from the same frames as the gate, at 640×480, sound off, the draw
threads Reluva's default. Each remedy is measured beside a run of the
build before it on the same day, as the container's speed isn't the
same from one day to the next. What was drawn is the same: on the
instruction clock (`-clock 100000`), 200 frames of `m1_austria01` (on
the draw threads and on the game's) and 260 of `m4_infiltrate05` gave
the same checksums of their pixels before and after each remedy, and
the `level` step its record.

| Run | Frames a second | Median, 95th, 99th, worst (ms) |
|---|---|---|
| `m1_austria01`, before the remedies | 15.1 | 65.2, 81.2, 89.1, 143.9 |
| `m1_austria01`, vertices shaded on the draw threads | 18.0 | 57.0, 66.7, 73.0, 128.9 |
| `m4_infiltrate05`, before the remedies | 33.6 | 29.1, 37.1, 42.0, 48.1 |
| `m4_infiltrate05`, vertices shaded on the draw threads | 36.5 | 26.7, 35.1, 38.9, 45.2 |

- **Vertex shading off the game's thread**
  ([directx.md](../../common/x86/directx.md)): a triangle draw through a
  vertex shader is shaded on the draw threads, shared among them, from
  copies taken at the draw; and the shaders run 16 vertices at a time.
  `m1_austria01`'s vertices on the game's thread went from 36.7 ms a
  frame to 1.5, its waits for the draw threads from 4.5 to 30.4, and
  the draw threads' time, added up, from 129 to 140 ms: shading on them
  costs less than it did on the game's thread, as it's batched. Its
  frame is now the game's code (18.7 ms) and then the draw threads
  finishing, most of their time rasterizing: 4 draw threads in the
  container, where the reference machine has 8. The fixed pipeline's
  vertices stay on the game's thread, about 1% of the vertex time.
- **The GPU set up in the tool** ([hosting.md](systems/hosting.md)):
  `reluva-tool nightfire host` now sets up GPU compute, so `-draw gpu`
  draws on the GPU where there is one. In the container there's none,
  and the run says so (no SDL GPU backend found, where before it was no
  GPU compute in the build) and draws on the draw threads. **Untested:**
  drawing on a GPU, and what it gains. There, vertex shaders run on the
  game's thread again, and the draws with a pixel shader or from a cube
  texture (8.4 of `m1_austria01`'s 250 a frame, 2 of
  `m4_infiltrate05`'s 32) on the game's thread alone, after the GPU's
  work is brought back.
- **The worst frames** (`-slowest`, with the sound on, as the gate has
  it): the game's own work, not Reluva's. `m1_austria01`'s worst, 144
  to 145 ms in two runs, is its 59th frame, as the level fades in: 36.8
  million guest instructions, 19.7 million of them in `vorbis.dll`,
  88 to 93 ms of the game's code, as it starts decoding its music. The
  next, 85 to 97 ms against a median of 57 to 64, are frames where
  `vorbis.dll` decodes another part of the music, about 4 million
  instructions every few frames, on top of the usual 8 million, with the
  draw threads' rasterizing (waits of 30 to 60 ms, more in frames of
  more draws); and one with 14 million instructions in `engine.dll` and
  `game.dll`, once, a level event *(inferred)*. Timed one by one over a
  whole run, its load too, the stand-ins taking a millisecond or more
  in a call were the game's other threads waiting (`Sleep`,
  `MsgWaitForMultipleObjects`), `Present` (the wait for the draw
  threads), a draw now and then, and a few calls a handful of times
  (`LeaveCriticalSection`, as another thread took its turn *(inferred)*,
  `VirtualAlloc` and `LoadLibraryA`). One thing of
  Reluva's was found, and doesn't change the frames: a texture used for
  the first time waits for every draw queued before it's decoded, once
  a frame in `m1_austria01` (it streams its textures in), 25 to 30 ms;
  without the wait the time goes to the wait at `Present` instead, as
  the draw threads have the same to draw. What would shorten the frames
  is the game's code overlapping the draw threads: `Present` waits for
  every draw before the frame is shown, so the game's next frame
  doesn't start until they're done, and the draw threads have nothing
  to draw while it runs. Flips can be shown a frame late
  (`DirectX::presentLate`), but the renderer's device is windowed, and
  Direct3D 8's `Present` to a window copies and waits. For
  the music, native code for `vorbis.dll`'s decoding, as the gate's
  sound remedy (a native `Audio.dll` first) has it.
- **The loads, where the instructions go:** `m1_austria01`'s load is
  12.9 billion guest instructions, 24 seconds in the container, 9.1
  billion of them in `RenderD3D.dll`. Counted by its code's pages (a
  build of one's own, the emulator's counting areas set a page each:
  [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#methods)), 7.9
  billion are in two pages, at 0x44045000 to 0x44046fff of the module
  as built (0x44bf5000 where the host puts it), 5.6 and 2.2 billion.
  Their routines fit 16 values into a block's colours and alphas, with
  3- and 4-colour and 6- and 8-step alpha modes, the way DXT's
  compressed blocks take them, from 0x440453e9 and 0x440456ee on *(from
  the code)*: the renderer compresses its textures as it loads them
  *(inferred)*. **Not done in this session:** native stand-ins for them.
  They're about 4 KB of branching x87 code with their callees, and a
  stand-in has to give the same bytes as they do in the emulator, whose
  x87 works in doubles, so the frames stay the same; and the tests
  can't hold the routines' bytes, which are the game's. What a stand-in
  needs: the routines' arguments and results read from their callers,
  each operation's rounding where the x87 code stores a float, the
  match by the routine's bytes' hash (as Need for Speed III's host
  does), and the frames' checksums and the `level` step to check it.
  Faster emulation of their loops (x87 compares read through `fnstsw`)
  is the other way, in the emulator for every game.
- **The whole set again** (`-gate`, sound on, 11 minutes 40 seconds),
  after the remedies, beside
  [the container's first](#the-gates-measurements-in-a-container) (the
  same kind of container, another day):

  | Run | Frames a second, before and after | Median, 99th, worst (ms), after |
  |---|---|---|
  | `m1_austria01`, 640×480, all | 13.5, 16.7 | 59.4, 87.4, 131.4 |
  | `m4_infiltrate05`, 640×480, all | 27.2, 31.0 | 31.8, 47.7, 53.7 |
  | `m1_austria01`, no pixel shaders | 15.5, 17.9 | 56.4, 81.3, 123.2 |
  | `m4_infiltrate05`, no pixel shaders | 26.9, 30.1 | 33.2, 48.8, 53.1 |
  | `m1_austria01`, one texture | 14.1, 16.0 | 61.7, 86.9, 118.7 |
  | `m4_infiltrate05`, one texture | 16.6, 21.6 | 44.3, 67.2, 73.4 |
  | `m1_austria01`, 1024×768, all | 8.1, 10.5 | 95.2, 128.9, 150.4 |
  | `m4_infiltrate05`, 1024×768, all | 15.5, 19.2 | 50.7, 69.0, 74.0 |
  | `m1_austria01`, `-draw gpu` (no GPU: the draw threads) | 14.0, 18.4 | 56.6, 69.8, 125.5 |
  | `m4_infiltrate05`, `-draw gpu` (no GPU: the draw threads) | 28.7, 33.2 | 28.5, 47.1, 51.7 |

  Loads: `m1_austria01` 24.4 seconds with native code for the blocks,
  73.7 without; `m7_island03` 36.6 and 113.4, as before but for the
  container's speed. No underruns, the same refusals. `m1_austria01`'s
  frame, at 640×480 under the first profile, is now 20.3 ms of the
  game's code, 1.6 of vertices and 32.3 waiting for the draw threads,
  whose time added up is 148 ms; its slowest, frame 61, is the music's
  start again. What this points at on the reference machine, with
  8 draw threads: the game's thread freed of its 26 ms of shading, the
  frame then the game's code, about 18 ms there, and the draw threads'
  rasterizing. Only a run there can say how far that goes.

#### The gate on the reference machine, after the remedies

2027-01-01, the maintainer's machine, `-gate` again, with the remedies
above; the GPU runs on its RTX 2080 this time:

| Run | Before | After | Worst (ms) |
|---|---|---|---|
| `m1_austria01`, 640×480, all | 19.0 | 20.0 | 153.7 |
| `m4_infiltrate05`, 640×480, all | 47.5 | 41.9 | 40.4 |
| `m1_austria01`, no pixel shaders | 22.3 | 21.2 | 180.0 |
| `m4_infiltrate05`, no pixel shaders | 47.0 | 43.6 | 34.2 |
| `m1_austria01`, 1024×768, all | 12.6 | 12.1 | 183.8 |
| `m4_infiltrate05`, 1024×768, all | 23.9 | 21.6 | 68.4 |
| `m1_austria01`, on the GPU | — | 16.4 | 164.1 |
| `m4_infiltrate05`, on the GPU | — | 63.3 | 112.7 |

Frames a second; no underruns in any run. Loads: `m1_austria01` 29.8
seconds, `m7_island03` 44.1.

- **Vertex shading moved, it didn't go:** on the game's thread
  `m1_austria01`'s vertices went from 26.1 ms a frame to 2.1, but its
  waiting for the draw threads went from 1.9 to 21.7, and the draw
  threads' time, added up, from 172 to 232 ms. As a windowed `Present`
  waits for its frame's drawing, the game's code doesn't overlap the
  draw threads, so the frame is still the game's code and then the
  drawing: 20 frames a second. `m4_infiltrate05` lost a little the same
  way.
- **On the GPU,** `m4_infiltrate05` runs at 63 frames a second, median
  14.6 ms, over the gate's line but for one frame of 112.7 ms.
  `m1_austria01` is slower there, 16.4: its vertices are shaded on the
  game's thread again (14.2 ms), and its 8 draws a frame with a pixel
  shader are drawn by the processor after the GPU's work is brought
  back (drawing 20.4 ms, presenting 5.6).
- **The worst frames are partly Reluva's:** besides the game's work
  (`vorbis.dll` starting the music, a level event in `engine.dll` and
  `game.dll`), they have 50 to 115 ms in Reluva's other stand-ins, the
  Windows and DirectX calls other than Direct3D's, which the slowest
  frames' list shows but the earlier reading didn't count. Which calls
  they are isn't known yet.
- **Against the gate:** still between a go and a no-go:
  `m4_infiltrate05` passes on the draw threads, `m1_austria01` doesn't
  under any profile or on the GPU.
- **What this names next:** the stand-ins' cost in the worst frames;
  the game's code overlapping the drawing, a windowed `Present` showing
  the frame before as a flip with `presentLate` does; on the GPU,
  vertex shaders and pixel shaders run there rather than on the
  processor; then the loads.

#### The gate's measurements in a container, round 2

2027-01-01, indicative only: the same kind of 4-thread Linux container
and build as [after the remedies](#the-gates-measurements-in-a-container-after-the-remedies),
the remedies the reference machine's run names. Each is measured beside
a run of the build before it on the same day, 300 frames from the
gate's, sound off; on the instruction clock, 200 frames of
`m1_austria01` (on the draw threads, on the game's thread and on the
GPU) and 260 of `m4_infiltrate05` gave the same checksums of their
pixels before and after each, and the `level` step its record.

- **The stand-ins in the worst frames:** `-slowest` now names the other
  stand-ins a frame spent most in. In the container, the music's start
  and the autosave: `FindFirstFileA`, `CreateFileA`, `CreateDirectoryA`
  and `MoveFileA`, as the game looks for loose files in several folders
  and Reluva, finding each path's names without regard to case, read
  every folder on the way each time. Folders' names are now kept while
  they don't change ([windows.md](../../common/x86/windows.md)): 200
  frames of `m1_austria01` with its load read 1,322 folders, not
  20,664, and those frames' `CreateFileA` went from 1.1 ms to 0.5,
  `FindFirstFileA` from 1.5 to 0.9. The rest of their time is the
  game's own code (`vorbis.dll` starting the music). Not measured on
  Windows, where the 50 to 115 ms were.
- **The game's code beside the drawing:** a windowed Direct3D 8
  `Present` shows the frame before, as a flip with `presentLate` does,
  while nothing reads what's drawn ([directx.md](../../common/x86/directx.md)).
  The host tool has it on the wall clock and off on the instruction
  clock, and says so (`-present-now` turns it off):

  | Run | Frames a second | Median, 95th, 99th, worst (ms) |
  |---|---|---|
  | `m1_austria01`, `-present-now` | 20.0 | 51.9, 61.0, 66.9, 112.8 |
  | `m1_austria01`, a `Present` late | 28.0 | 37.4, 52.4, 59.5, 105.9 |
  | `m4_infiltrate05`, `-present-now` | 40.2 | 23.7, 32.0, 35.2, 38.9 |
  | `m4_infiltrate05`, a `Present` late | 50.3 | 19.6, 25.0, 28.2, 43.6 |

  `m1_austria01`'s waiting for the draw threads went from 28.1 ms a
  frame to 10.7. Frames shown a `Present` late looked right; a fade to
  black, timed by the clock, has more frames at a higher rate.
- **On the GPU:** a vertex shader's draws are shaded on the draw
  threads, as without the GPU, and given to the GPU in their turn; a
  draw it can't draw (a pixel shader's) brings back only its own target
  and depth buffer. The container has no GPU; on a software Vulkan
  device (Mesa's lavapipe, which draws on the processor, so this says
  nothing of a GPU's speed), 100 frames of `m1_austria01` went from 8.5
  frames a second to 9.9, its vertices on the game's thread from 14.4
  ms a frame to 1.2. **Untested on a real GPU.** Pixel shaders on the
  GPU aren't done: the kernel would need their instructions, modifiers,
  texture addressing and cube textures, in its Metal source too
  ([directx.md](../../common/x86/directx.md#drawing-on-the-gpu)).
- **The loads:** not done in this round; as recorded
  [after the remedies](#the-gates-measurements-in-a-container-after-the-remedies).
- **The whole set again** (`-gate`, sound on, about 12 minutes), beside
  the container's after the first remedies (another day):

  | Run | Frames a second, before and after | Median, 99th, worst (ms), after |
  |---|---|---|
  | `m1_austria01`, 640×480, all | 16.7, 25.6 | 39.4, 69.7, 117.8 |
  | `m4_infiltrate05`, 640×480, all | 31.0, 50.1 | 19.6, 29.3, 44.3 |
  | `m1_austria01`, no pixel shaders | 17.9, 27.0 | 37.2, 64.8, 131.7 |
  | `m4_infiltrate05`, no pixel shaders | 30.1, 43.6 | 22.6, 30.2, 33.8 |
  | `m1_austria01`, one texture | 16.0, 25.0 | 40.0, 64.7, 134.6 |
  | `m4_infiltrate05`, one texture | 21.6, 21.2 | 50.4, 59.8, 104.0 |
  | `m1_austria01`, 1024×768, all | 10.5, 13.1 | 74.7, 145.6, 173.5 |
  | `m4_infiltrate05`, 1024×768, all | 19.2, 20.9 | 45.4, 74.0, 102.3 |
  | `m1_austria01`, `-draw gpu` | 18.4, 8.7 | 113.5, 153.7, 178.4 |
  | `m4_infiltrate05`, `-draw gpu` | 33.2, 17.2 | 55.5, 88.0, 96.3 |

  The `-draw gpu` runs were on the draw threads before, with no GPU,
  and on lavapipe now, so they aren't to be compared. Loads:
  `m1_austria01` 23.5 seconds with native code for the blocks, 70.0
  without; `m7_island03` 36.9 and 110.4. No underruns. `m1_austria01`'s
  frame at 640×480 is now 22.5 ms of the game's code, 1.3 of vertices
  and 10.3 waiting for the draw threads; its slowest, frame 71, is the
  music's start, 83.2 ms of the game's code and 5.1 of other
  stand-ins. On the reference machine, where its frame was the game's
  code and then the drawing, the two now overlap; only a run there can
  say how far that goes.

#### The gate on the reference machine, round 2

2027-01-01, the maintainer's machine, `-gate` with round 2's remedies,
a windowed `Present` shown a `Present` late:

| Run | After round 1 | After round 2 | Worst (ms) |
|---|---|---|---|
| `m1_austria01`, 640×480, all | 20.0 | 27.9 | 131.8 |
| `m4_infiltrate05`, 640×480, all | 41.9 | 53.1 | 80.3 |
| `m1_austria01`, no pixel shaders | 21.2 | 30.3 | 158.4 |
| `m4_infiltrate05`, no pixel shaders | 43.6 | 58.8 | 88.5 |
| `m1_austria01`, one texture | — | 28.3 | 164.6 |
| `m4_infiltrate05`, one texture | — | 31.4 | 49.8 |
| `m1_austria01`, 1024×768, all | 12.1 | 15.9 | 159.3 |
| `m4_infiltrate05`, 1024×768, all | 21.6 | 28.5 | 61.4 |
| `m1_austria01`, on the GPU | 16.4 | 19.7 | 129.3 |
| `m4_infiltrate05`, on the GPU | 63.3 | 66.8 | 85.8 |

Frames a second. No underruns but `m1_austria01` at 1024×768, 16.
Loads: `m1_austria01` 25.4 seconds with native code for the blocks,
113.2 without; `m7_island03` 38.5 and 177.6.

- **The frame as a whole:** `m1_austria01`'s waiting for the draw
  threads went from 21.7 ms a frame to 3.2; its frame is now mostly
  the game's code, 23.4 ms.
- **The worst frames are two events:**
  - **The autosave,** the worst in every run but the one-texture
    `m4_infiltrate05`'s: 50 to 120 ms of Reluva's file calls,
    `CreateFileA` about 20, `MoveFileA` 11, `CreateDirectoryA` 6,
    `CloseHandle` 7 to 55. The same calls took about a millisecond in
    the container, so Reluva's files are much slower on Windows; the
    folders' names kept in round 2 didn't reach it.
  - **The music's start,** near the 76th frame: 70 to 95 ms of the
    game's code, 19.7 million instructions of `vorbis.dll`, and 17 to
    30 ms of `FindFirstFileA` and `CreateFileA`. The game starts the
    music on a thread of its own; whether that thread could run beside
    the game's isn't yet known.
- **On the GPU,** `m1_austria01` is slower than on the draw threads:
  its drawing, 24.0 ms a frame, is still on the game's thread, with its
  8 draws a frame with a pixel shader drawn by the processor.
- **Against the gate:** still between a go and a no-go. Without pixel
  shaders both maps are over 30 frames a second, but each has a worst
  frame over 50 ms, and `m7_island03`'s load is over 30 seconds.
- **What this names next:** Reluva's file calls on Windows; whether the
  music's thread can run beside the game's; then the loads. The gate's
  worst frame is kept as it is, one-off events counted.

#### The gate's measurements in a container, round 3

2027-01-01, indicative only: the same kind of 4-thread Linux container
and build as [round 2](#the-gates-measurements-in-a-container-round-2),
the remedies the [reference machine's round 2](#the-gate-on-the-reference-machine-round-2)
names. On the instruction clock, 200 frames of `m1_austria01` and 260
of `m4_infiltrate05` gave the same checksums of their pixels before
and after each, and the `level` step its record.

- **Reluva's file calls, for Windows:** the drives now ask the host's
  file system as little as they can, as each question costs tens of
  microseconds on Windows ([windows.md](../../common/x86/windows.md)).
  On Windows and macOS, whose file systems ignore case, a folder's
  names once read are taken without asking again. `-slowest` gives each
  frame's files opened, paths asked about and folders read, searched
  and made. In the container, with the Windows and macOS way tried:
  the autosave asked 70 questions of the file system and read 3
  folders, where that way had asked 257 and read 20; the music's start
  searched 1 folder, not 36, and asked 107 questions, not 394 (Linux's
  own way, which still looks at folders' times, 375). `CloseHandle` is
  `fclose`, with nothing flushed to the disk; the 7 to 55 ms it took on
  the reference machine may be Windows Defender scanning the file just
  written, which isn't worked around. **Untested on Windows.**
- **The music's start:** the 19.7 million instructions of `vorbis.dll`
  in that frame run on the game's own thread. Counted by thread, frame
  68 of `m1_austria01` (on the wall clock) ran 36.8 million
  instructions on the main thread, and the two threads the game had
  just made, above normal priority, 17 each, as they waited in
  `MsgWaitForMultipleObjects`. One of them then decodes as the music
  plays, 13.9 million instructions over frames 68 to 100, about 4
  million every few frames *(inferred)*, taking its turns from the
  main thread by its priority. Reluva runs guest threads one at a time
  on its one processor, by design: one set of registers and one cache
  of decoded and native code, stand-ins whose state isn't guarded, and
  memory with no rules for two writers, so that on the instruction
  clock every run is the same. To run a thread beside the game's would
  take a second processor core over the same memory, the stand-ins
  locked, the cache's invalidation made safe between the two, and the
  instruction clock still running them one at a time: too much for
  this round. Nothing was changed; had it been, the decoding thread's
  turns would save about 20 ms in the frames it decodes in, and the
  start nothing, as that's the game's own thread's work. The start's
  `FindFirstFileA` and `CreateFileA` are Reluva's lookups, cut as above.
- **The loads:** the renderer's two routines that fit a block's alphas
  and colours as it compresses its textures now run natively,
  bit for bit as in the emulator, checked so on every call of
  `m1_austria01`'s and `m7_island03`'s loads with `-texture-blocks
  compare` ([research/texture-blocks.md](research/texture-blocks.md)):

  | Load | Routines run (`-texture-blocks emulated`) | Native | Their calls |
  |---|---|---|---|
  | `m1_austria01` | 25.4 seconds | 21.1 | 808,954 |
  | `m7_island03` | 39.7 seconds | 32.0 | 1,295,642 |

  The instructions counted are the same either way. On the
  instruction clock the routine runs where a thread's slice comes among
  its instructions, a fifth of the calls. What's left of the loads is
  the rest of the game's code, with the 2.2 billion instructions of
  `m1_austria01`'s in the next page of `RenderD3D.dll`'s, not looked
  at in this round.
- **The pixel-shader draws on the processor:** not done in this round.
- **The whole set again** (`-gate`, sound on), beside
  [round 2's](#the-gates-measurements-in-a-container-round-2) (another
  day):

  | Run | Frames a second, round 2 and now | Median, 99th, worst (ms), now |
  |---|---|---|
  | `m1_austria01`, 640×480, all | 25.6, 18.9 | 50.1, 101.6, 184.1 |
  | `m4_infiltrate05`, 640×480, all | 50.1, 34.0 | 28.5, 40.7, 53.6 |
  | `m1_austria01`, no pixel shaders | 27.0, 20.8 | 46.0, 85.8, 185.9 |
  | `m4_infiltrate05`, no pixel shaders | 43.6, 32.7 | 29.7, 42.9, 48.8 |
  | `m1_austria01`, one texture | 25.0, 16.9 | 56.9, 109.4, 210.6 |
  | `m4_infiltrate05`, one texture | 21.2, 16.8 | 58.3, 77.7, 121.8 |
  | `m1_austria01`, 1024×768, all | 13.1, 9.6 | 102.2, 229.1, 252.8 |
  | `m4_infiltrate05`, 1024×768, all | 20.9, 13.9 | 71.1, 93.5, 158.2 |
  | `m1_austria01`, `-draw gpu` | 8.7, 6.2 | 162.8, 206.4, 214.2 |
  | `m4_infiltrate05`, `-draw gpu` | 17.2, 14.0 | 72.0, 97.5, 100.9 |

  The container was slower that day, not the build: `m1_austria01`
  with the build before this round gave 21.5 frames a second (300
  frames, sound on) where round 2's gave 25.6, and the game's code ran
  at 149 million instructions a second in the first run. So the set
  isn't to be compared with round 2's run by run. Loads:
  `m1_austria01` 23.7 seconds with native code for the blocks, 72.5
  without; `m7_island03` 31.2 and 100.2 (round 2's: 23.5 and 70.0,
  36.9 and 110.4). No underruns. The slowest frame of
  `m1_austria01`'s first run is the music's start, 133.9 ms of the
  game's code; its autosave asked 379 questions of the file system and
  read 11 folders for names, on Linux's way.

#### The gate on the reference machine, round 3

2027-01-02, the maintainer's machine, `-gate` with round 3's remedies:

| Run | After round 2 | After round 3 | Worst (ms), round 2 and 3 |
|---|---|---|---|
| `m1_austria01`, 640×480, all | 27.9 | 28.0 | 131.8, 152.1 |
| `m4_infiltrate05`, 640×480, all | 53.1 | 58.6 | 80.3, 56.0 |
| `m1_austria01`, no pixel shaders | 30.3 | 29.5 | 158.4, 104.0 |
| `m4_infiltrate05`, no pixel shaders | 58.8 | 56.6 | 88.5, 58.1 |
| `m1_austria01`, one texture | 28.3 | 29.8 | 164.6, 107.3 |
| `m4_infiltrate05`, one texture | 31.4 | 30.3 | 49.8, 56.9 |
| `m1_austria01`, 1024×768, all | 15.9 | 17.1 | 159.3, 134.8 |
| `m4_infiltrate05`, 1024×768, all | 28.5 | 29.3 | 61.4, 65.7 |
| `m1_austria01`, on the GPU | 19.7 | 19.4 | 129.3, 128.3 |
| `m4_infiltrate05`, on the GPU | 66.8 | 67.0 | 85.8, 51.2 |

Frames a second. No underruns anywhere, 1024×768 included. Loads,
with native code for the blocks and without: `m1_austria01` 27.35
seconds and 91.72 (round 2: 25.35 and 113.19); `m7_island03` 42.17
and 146.10 (38.48 and 177.58).

- **The loads got slower with native code for the blocks:** every
  `m1_austria01` run's load was about 27.6 seconds, where round 2's
  were about 25.3, and `m7_island03`'s went from 38.5 to 42.2; without
  it they got much faster, 113 to 92 and 178 to 146. So on this
  machine's build (clang, `x64-clang-release`) the renderer's block
  fits run natively lose to the same routines run as native code,
  where in the container they won: a regression of round 3's.
- **The music's start,** near the 74th frame of `m1_austria01`: about
  75 ms of the game's code, 19.7 million instructions of `vorbis.dll`
  on the game's own thread. With the worst-frame rule kept as it is,
  `m1_austria01` can't pass while that decoding is emulated.
- **The autosave:** its stand-ins went from about 50 ms to 25:
  `CreateFileA` from 20 to 4 or 5, `MoveFileA` from 11 to 6,
  `CreateDirectoryA` from 6 to 4, the frame asking about 133 paths and
  reading 3 folders. `CloseHandle` is still 7 or 8 ms, and 53 in two
  runs, with nothing flushed: most likely Windows Defender scanning
  the files just written as they close, unconfirmed *(inferred)*.
- **Against the gate:** still between a go and a no-go. The frame
  rates are near round 2's, `m4_infiltrate05`'s worst frames now near
  50 ms; `m1_austria01`'s worst are the music's start and the
  autosave, and `m7_island03`'s load is over 30 seconds.
- **What this names next:** why the native block fits lose on this
  build, the music decoded natively, and the autosave's closes taken
  off the game's thread.

#### The gate's measurements in a container, round 4

2027-01-02, indicative only: the same kind of 4-thread Linux container
and build as [round 3](#the-gates-measurements-in-a-container-round-3),
the remedies the [reference machine's round 3](#the-gate-on-the-reference-machine-round-3)
names. On the instruction clock, 200 frames of `m1_austria01` and 260
of `m4_infiltrate05` gave the same checksums of their pixels before and
after each, and the `level` step its record; `m4_infiltrate05`'s with
its files closed behind too.

- **The loads' regression:** not found, and so not fixed. In the
  container the renderer's block fits still win run natively: three
  loads of `m1_austria01` each way, alternated, 25.2 to 28.4 seconds
  against 31.6 to 33.5 with its own routines run, and two each without
  native code for the blocks, 76.1 and 79.6 against 100.2 and 105.1
  ([research/texture-blocks.md](research/texture-blocks.md#how-fast)).
  A fit costs about 2.5 µs natively, and the call round it 0.4; nothing
  in that is Windows' alone, but each call read the clock twice, whose
  cost there depends on the machine's timer. The fits now go untimed,
  and the time of a thread given its turn back is charged to that
  thread: before, a thread's 200 ms sleeps during a load took 3 to 9
  seconds of the main thread's code as `Sleep`. The fits stay native by
  default. `-gate` now loads each map three ways, the third with the
  renderer's own block fits, and each load gives where its wall clock
  went, the file work, the fits stood in for, the native calls and what
  a read of the clock costs (23 to 31 ns here, once 70), so that the reference
  machine's run says where its seconds go.
- **The music decoded natively** (`-vorbis native`, the default on the
  wall clock; [systems/hosting.md](systems/hosting.md#in-reluva)):
  `vorbisfile.dll`'s three calls answered with stb_vorbis, and it,
  `vorbis.dll` and `ogg.dll` not loaded. All 49 music files of a retail
  1.0 install decoded both ways have the same channels, rate and length,
  and 0.08% of their samples differ, by 1 in 32768
  ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#by-choice)); decoding
  them all took 110 seconds emulated and 5.7 natively. In
  `m1_austria01`, two runs each way, alternated: the music's start, near
  the 59th frame, from 37 million instructions to 13 and from 185 or
  187 ms to 116 or 134, no longer the slowest frame; a frame from about
  8.2 million instructions to 7.2. The frame rates didn't move beyond
  the container's noise (16.1 and 14.8 frames a second emulated, 17.0
  and 14.8 native).
- **The autosave's closes** (`-closes behind`, the default on Windows on
  the wall clock; [windows.md](../../common/x86/windows.md)): the files
  written closed on a thread of their own, the game waiting only where
  it moves, removes or writes one still being closed. In the container
  `m4_infiltrate05`'s autosave closed 4 files so and waited for none,
  reading back what it had just written without waiting; but there a
  close takes under a millisecond anyway, so the effect is for the
  reference machine to show. Its rename and removal stay on the game's
  thread, as the file renamed is written anew straight after, which
  would wait for them. **Untested on Windows.** Whether the closes are
  Windows Defender's is still unconfirmed; the check is in
  [How to run the gate](#how-to-run-the-gate).
- **The pixel-shader draws on the processor:** not done in this round.
- **The whole set again** (`-gate`, sound on, 16 runs, 16 minutes), on a
  slower day than round 3's, not to be compared with it run by run:
  `m1_austria01`'s first run went at 107 million instructions a second
  and 14.5 frames a second, where the build with only the first of this
  round's remedies gave 16.8 the same day:

  | Run | Frames a second | Median, 99th, worst (ms) |
  |---|---|---|
  | `m1_austria01`, 640×480, all | 14.5 | 68.7, 136.8, 145.5 |
  | `m4_infiltrate05`, 640×480, all | 25.7 | 41.8, 54.5, 56.9 |
  | `m1_austria01`, no pixel shaders | 14.7 | 67.7, 131.2, 153.6 |
  | `m4_infiltrate05`, no pixel shaders | 23.9 | 42.5, 57.3, 85.5 |
  | `m1_austria01`, one texture | 13.3 | 75.1, 148.9, 168.2 |
  | `m4_infiltrate05`, one texture | 11.6 | 84.2, 124.4, 188.3 |
  | `m1_austria01`, 1024×768, all | 6.9 | 155.1, 289.3, 312.9 |
  | `m4_infiltrate05`, 1024×768, all | 10.4 | 98.5, 128.7, 131.4 |
  | `m1_austria01`, `-draw gpu` | 5.2 | 199.8, 231.2, 242.6 |
  | `m4_infiltrate05`, `-draw gpu` | 11.2 | 91.5, 113.8, 125.6 |

  Loads, in seconds, with the block fits native, with the renderer's
  own, and without native code for the blocks: `m1_austria01` 25.6,
  30.8 and 74.3; `m7_island03` 38.1, 47.0 and 115.2. No underruns.

#### The gate on the reference machine, round 4

2027-01-02, the maintainer's machine, `-gate` with round 4's remedies:

| Run | After round 3 | After round 4 | Worst (ms), round 3 and 4 | Underruns, round 4 |
|---|---|---|---|---|
| `m1_austria01`, 640×480, all | 28.0 | 27.3 | 152.1, 96.6 | 4 |
| `m4_infiltrate05`, 640×480, all | 58.6 | 54.8 | 56.0, 52.4 | 6 |
| `m1_austria01`, no pixel shaders | 29.5 | 29.6 | 104.0, 85.4 | 2 |
| `m4_infiltrate05`, no pixel shaders | 56.6 | 57.4 | 58.1, 42.7 | 3 |
| `m1_austria01`, one texture | 29.8 | 28.0 | 107.3, 86.2 | 1 |
| `m4_infiltrate05`, one texture | 30.3 | 29.8 | 56.9, 72.1 | 18 |
| `m1_austria01`, 1024×768, all | 17.1 | 16.0 | 134.8, 116.0 | 42 |
| `m4_infiltrate05`, 1024×768, all | 29.3 | 28.3 | 65.7, 70.3 | 27 |
| `m1_austria01`, on the GPU | 19.4 | 19.0 | 128.3, 98.8 | 0 |
| `m4_infiltrate05`, on the GPU | 67.0 | 69.6 | 51.2, 49.8 | 0 |

Frames a second. Round 3 had no underruns anywhere. Loads, in seconds,
with the block fits native, with the renderer's own, and without
native code for the blocks: `m1_austria01` 28.16, 24.24 and 109.51
(round 3: 27.35, —, 91.72); `m7_island03` 43.84, 37.71 and 175.32
(42.17, —, 146.10).

- **`m4_infiltrate05` on the GPU passes:** 69.6 frames a second, its
  worst frame 49.8 ms, the autosave, and no underruns.
- **The music's start,** near the 74th frame of `m1_austria01`: 68 to
  85 ms, of which 36 to 49 are the game's code, about 13 million
  instructions, and the rest waiting for drawing and the stand-ins for
  finding and opening its file; `ov_read` about 1.4 ms.
- **The autosave:** `CloseHandle` no longer among its costs; its
  stand-ins about 20 ms, `MoveFileA` 6 or 7, `CreateFileA` 4 or 5,
  `CreateDirectoryA` 3.5 to 4, `DeleteFileA` 0.7 to 5.6. Its frame is
  about 15.9 million instructions, 47.6 ms of the game's code, about
  3 ns an instruction.
- **The sound underran** on every run with the draw threads, 1 to 6
  times at 640×480 but 18 in `m4_infiltrate05`'s one-texture run, and
  27 to 42 at 1024×768; never on the GPU. Round 3's build, which
  decoded the music emulated, had none; the native decoding is the
  likely cause, unconfirmed *(inferred)*.
- **The loads with the renderer's block fits native are slower** than
  with its own routines: `m1_austria01` 28.16 seconds against 24.24,
  `m7_island03` 43.84 against 37.71, the difference all in the game's
  code, whose time holds the fits'. So on this machine's build a fit
  costs several times what it does in the container, where native
  still wins; going untimed didn't change it.
- **Against the gate:** still between a go and a no-go. To bring the
  music's start and the autosave's frames under 50 ms, the emulator
  would have to run that code 1.2 to 1.5 times as fast.
- **What this names next:** the underruns, the block fits' cost on
  this build, and the emulator's speed on the game's one-off frames.

#### The gate's measurements in a container, round 5

2027-01-02, indicative only: the same kind of 4-thread Linux container
and build as [round 4](#the-gates-measurements-in-a-container-round-4),
the remedies the [reference machine's round 4](#the-gate-on-the-reference-machine-round-4)
names. Every engine's tests and the game-files steps passed after each,
the checksums of the pixels on the instruction clock the same.

- **The underruns:** none in the container with either decoder (three
  profiles each way), so the cause was found by making the mixer late,
  8 ms every seventh time it mixed without catching up: 196 underruns
  in 200 frames of `m1_austria01` with the music decoded natively, 276
  emulated. The game writes each quarter of its looping music buffer
  when the play position, which follows the clock, leaves it, so a
  mixer behind the clock hears the quarter stale before it's rewritten.
  The play position the game is told, and its notifications, now wait
  for a mixer up to 100 ms behind
  ([dsound.md](../../common/x86/dsound.md)): the same test gave 0 and
  0, and 0 with the mixer late by 30 ms. That this is the reference
  machine's cause, where the draw threads keep the mixer's thread from
  its turn, is *inferred*; why round 3's build had none there is not
  known. **Untested on Windows.**
- **The block fits on Windows:** the renderer's own routines are now the
  default there (`-texture-blocks` still chooses), as they were faster
  on the reference machine by about 5 µs a fit
  ([research/texture-blocks.md](research/texture-blocks.md#how-fast)).
  The likely cause of the native fits' cost there, *inferred*: their
  compares asked `std::isnan`, which with Visual Studio's headers before
  2022 17.12 is a call into the C runtime; they, and the x87 unit's
  compares, now find a NaN by comparing alone, with the same results
  (`-texture-blocks compare` over `m1_austria01`'s load: 808,954 fits,
  none differing). Whether that closes the gap is for the reference
  machine's next run to show.
- **The emulator's speed:** profiled in
  [jit.md](../../common/x86/jit.md#how-it-works): the one-off frames run
  at the same few nanoseconds an instruction as the rest, only 13 to 18
  million of them; about half their thread is the made code and an
  eighth making blocks. `ReadFile` had every block check its bytes after
  each read: the music's start checked 27,800 blocks, now 6,100, and
  `m1_austria01`'s load took 23.55 seconds against 24.3, back to back
  ([cpu.md](../../common/x86/cpu.md)). Nothing found gives the 1.2 to
  1.5 times the frames need: a table of twice the slots didn't, and the
  made code itself, 70% of an ordinary frame's thread, is what's left.
- **The pixel-shader draws on the processor:** not done in this round.
- **The whole set again** (`-gate`, sound on, 16 runs, 14 minutes), on a
  faster day than round 4's, not to be compared with it run by run:

  | Run | Frames a second | Median, 99th, worst (ms) |
  |---|---|---|
  | `m1_austria01`, 640×480, all | 16.2 | 60.8, 100.5, 119.5 |
  | `m4_infiltrate05`, 640×480, all | 29.4 | 32.3, 51.3, 58.8 |
  | `m1_austria01`, no pixel shaders | 17.9 | 55.8, 94.9, 110.0 |
  | `m4_infiltrate05`, no pixel shaders | 31.3 | 30.7, 47.6, 51.8 |
  | `m1_austria01`, one texture | 15.6 | 60.7, 128.0, 139.5 |
  | `m4_infiltrate05`, one texture | 15.6 | 58.6, 100.5, 113.1 |
  | `m1_austria01`, 1024×768, all | 8.1 | 115.9, 289.8, 321.8 |
  | `m4_infiltrate05`, 1024×768, all | 16.0 | 60.3, 97.5, 118.7 |
  | `m1_austria01`, `-draw gpu` | 6.4 | 152.5, 225.8, 234.2 |
  | `m4_infiltrate05`, `-draw gpu` | 13.8 | 69.6, 101.6, 113.0 |

  Loads, in seconds, with the block fits native, with the renderer's
  own, and without native code for the blocks: `m1_austria01` 23.98,
  29.27 and 70.75; `m7_island03` 36.66, 45.34 and 112.68. No underruns.
  The music's start, frame 62 of `m1_austria01`, took 110.0 ms, 54.1 of
  them the game's code.

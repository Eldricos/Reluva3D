# Star Trek: Legacy: plan

## Goal

The English PC retail release (Mad Doc Software, Bethesda Softworks,
December 2006, one DVD), version 1.0 and its official patches 1.1 and
1.2, imported from the DVD or added as an installed folder, and played
from its own files: the intro movies, the main menu and its screens, the
campaign's 15 missions in its three eras, skirmish against the computer
(deathmatch and planet capture), co-op wave, the saves and profiles the
game keeps, the options, and multiplayer between copies of Reluva. The
Xbox 360 version isn't a goal.

### What the files show

From a first look at the DVD's image and an install made from it, read
and never run. The details, each with its source and confidence, are in
[research/](research/README.md); each fact moves to its page in
`formats/` or `systems/` as the code that relies on it is written.

- **The program is Mad Doc's own, grown from Star Trek: Armada II.**
  `Legacy.exe` is 3.6 MB, built with Visual C++ 7.1: 2.8 MB of code,
  14,000 to 17,600 functions by how they are counted, and 890 C++
  classes. It isn't packed or
  protected and has no disc check. Its arithmetic is x87 only, with no
  SSE ([program.md](research/program.md)).
- **It draws with Direct3D 9 and HLSL effects compiled as it loads.**
  The game compiles each of its 36 effect sources (`.fx`) with D3DX when
  it loads them. The `.fxo` files beside them are Xbox 360 binaries
  *(inferred)*, which it opens and sets aside. The PC's effects use
  shader models 1.1 to 2.0 (`ps_2_b` at most: the 3.0 code is the
  Xbox's), cube and volume textures, stencil, a copy of the screen, and
  render targets for bloom, glow and motion blur. 16 of them can also
  draw with no shaders, by a technique they share; 11 go down to shader
  model 1.1, and 9 need 2.0. For each effect the program picks the best
  technique the card can run within the player's Graphics Detail
  ([graphics.md](research/graphics.md#effects)).
- **The missions are native code.** Each is a pair of DLLs: a script
  (`*S.dsl`) and its rules (`*R.drl`), 19 pairs in all. The scripts
  import only KERNEL32, the rules KERNEL32 and their script. They reach
  the game only through C++ objects it hands them: a 420-entry
  `ScriptInterface`, of which they use 224 entries, and seven small
  classes with 18 more ([missions.md](research/missions.md)).
- **The game's objects are data.** 1,670 text object definitions (ODF,
  from Battlezone and Armada) are packed into `db.pak`, which wins over the
  loose files. The game also parses C-like headers at run time
  (`RTS_CFG.h`, the AI's `.aip` and `.frm`), plus `config.cfg`, XML for
  the interface and its strings, and CSV sound tables
  ([data-files.md](research/data-files.md)).
- **The models are Mad3D (`.m3d`), descended from Armada's SOD.** There
  are 1,203 files in versions 1.0 to 2.06 under three magics. A reader of
  ours reads 1,192 of them to their end; the rest are 8 older than the
  game accepts and 3 copies of one file that the game itself misreads
  ([graphics.md](research/graphics.md#models)).
- **Maps are `.sol` files of tagged binary records** (66 maps). Every
  map's mission class is an empty one: the logic is all in the DLLs
  ([missions.md](research/missions.md#maps)).
- **Reluva already decodes most of the media**: 7,794 WAV files (16-bit
  PCM), 40 Ogg Vorbis tracks, 37 Bink movies (revision `i`, 1280 x 720),
  TGA pictures and cursors. Nothing shared yet reads its 3,307 DDS
  textures (DXT1, DXT3, DXT5 and 32-bit; 29 volumes, 4 cubes)
  ([sound-and-movies.md](research/sound-and-movies.md),
  [graphics.md](research/graphics.md#textures)).
- **Sound and input are DirectX 8 era**: DirectSound with its 3D buffers
  (no EAX, no Doppler) and DirectInput 8 for keys, mouse and pad. The
  game never uses XInput.
- **Multiplayer is lockstep**, with a synchronised random generator and
  checksums of the game's state, in the game's own `NetworkManager.dll`.
  That DLL talks to GameSpy (shut down in 2014) and DirectPlay 8 with
  DirectPlay Voice ([program.md](research/program.md#networking)).
- **The DVD is an InstallShield 11 setup over Windows Installer.** The
  setup copies all 14,529 files (3.4 GB), so nothing is left on the disc,
  and the program checks for no disc
  ([systems/game-files.md](systems/game-files.md#the-install)). For
  phase 6: the files are in a Microsoft cabinet spanning two volumes,
  compressed with MSZIP and named by the MSI's keys
  ([disc-and-install.md](research/disc-and-install.md)).
- **There are three releases,** told apart by their files' sizes and
  hashes, as the version resource never changes
  ([systems/game-files.md](systems/game-files.md#telling-releases-apart)).
  The patches 1.1 (December 2006) and 1.2 (February 2007) replace
  `Legacy.exe` and some interface files; 1.2 also replaces
  `NetworkManager.dll` and the five full-screen effects. No patch changes
  the missions, and each program has the same 420-entry `ScriptInterface`
  and asks the missions for the same version, so one mission host should
  serve all three *(inferred)*.
- **Players save between missions, not in them**: an autosave, the
  campaign's state and profiles, in `My Documents\STLSave`; the save
  button in a mission shows only with a setting that is off by default
  and not in `config.cfg` ([missions.md](research/missions.md)).
  Multiplayer games can be saved too. No save file is at hand, and the
  formats aren't worked out.

## Phases

Each phase ends with something that runs, is tested and is committed.
Shared code goes on `common/...` branches and pull requests of its own
([COMMIT_STANDARD.md](../../COMMIT_STANDARD.md)), each with its page in
`docs/common/` and unit tests on data made in code.

1. **The engine's start** (done): the template, these pages, the
   first look's notes in [research/](research/README.md), and the
   engine's row in the main README.
2. **Detection** (done, [systems/game-files.md](systems/game-files.md)):
   a table of releases (`kReleases`) for 1.0, 1.1 and 1.2, keyed on
   `Legacy.exe`, `NetworkManager.dll`, `db.pak` and the English edition's
   marker file ([signatures](systems/game-files.md#telling-releases-apart)),
   for *Add Game...* on an installed folder; a folder that isn't one of
   them is still found, as an unknown release, and warned of. *Import
   Game...* from an installed folder copies it, `DirectX/` left out
   (`addFolderToImport`); the DVD is recognised, and its import waits for
   the installed folder.
3. **Probes** (done, [systems/running.md](systems/running.md)), cheap,
   to size what each [way](#two-ways-to-play-it) needs before the large
   shared work, each run on 1.0, 1.1 and 1.2:
   - `reluva-tool media-needs` knows Direct3D 9, D3DX9, DirectInput 8,
     DirectPlay 8, MSVCP71 and `binkw32.dll`, and with `-unbound` asks the
     loader what it leaves unbound with every stand-in of Reluva's shared
     code (`src/emulation/x86/media_needs.cpp`). Of `Legacy.exe` and
     `NetworkManager.dll` that is 220 imports in 1.0, 195 different
     functions: MSVCP71's 145, D3DX9's 23, Bink's 10, and 17 of Windows
     and the C runtime (16 in 1.1 and 1.2). Direct3D 9 is loaded by name,
     and DirectPlay 8 and its Voice are COM, for network play.
   - Each mission's pair of DLLs, `STL13S.dsl` and `STL13R.drl` first,
     loaded in the interpreter as the program loads them, against the
     game's objects made up, which log each call
     (`reluva-tool stlegacy mission`): all 19 agree on version 0x54,
     register their rules (773 in all) and their 1,422 subscriptions, and
     get to their first call into the game (`STL13`'s is
     `ScriptInterface` +0x1d8). With each call answered, they run their
     start and one call of every condition, action and step without a
     fault, calling 206 of the interface's 420 slots (their code calls
     225).
   - `Legacy.exe` and `NetworkManager.dll` loaded and run
     (`reluva-tool stlegacy start`), up to the first call nothing stands
     in for: MSVCP71's `std::string` constructor, 121 instructions into
     `NetworkManager.dll`'s start-up. On the game's own C runtimes, for
     the probe only, the program got as far as its splash window, then
     faulted, as Reluva's folder listing left out the game's files
     (fixed in phase 4).
   - A [list](research/to-record.md) for a person with Windows and a
     Direct3D 9 card of what to record on the original: each effect at
     each Graphics Detail, the start and the menus, the cameras, the frame
     rates, saves and the files it writes. The program's sync log is
     written only when a network game goes out of sync
     ([program.md](research/program.md#the-sync-log)), so it is asked for
     only from a LAN game of two PCs.
4. **The hosted spike and [the gate](#the-gate)** (done; the gate chose A): `Legacy.exe` in
   the x86 interpreter, with Windows stood in for as far as it asks. Done:
   MSVCP71, built as Reluva's own DLL as MSVCP60 is
   ([msvcp71.md](../../common/x86/msvcp71.md)), for the 145 functions the
   two files call; the shared folder listing showing a drive's own files
   beside the save folder's
   ([windows.md](../../common/x86/windows.md#drives-adddrive)); and the
   17 Windows and C runtime calls that weren't there (16 in 1.1 and 1.2;
   [running.md](systems/running.md#what-the-program-calls)), for a
   program with no desktop: nothing is run, no file box shown, the
   host's pointers left alone. Then, shared: the ten functions of
   `binkw32.dll` it calls, answered by Reluva's Bink decoder
   ([bink.md](../../common/x86/bink.md)); a DDS reader (2D, cube and
   volume; DXT1 to DXT5 and uncompressed; mipmaps) with the emulator's
   DXT block decoder moved beside it, which reads all 3,307 of the
   game's ([dds.md](../../common/graphics/dds.md)); and `d3dx9_27.dll`'s
   11 functions that need no device
   ([d3dx9.md](../../common/x86/d3dx9.md)). Then, shared, Direct3D 9 as
   a device that only records what it's asked to draw, answering as one
   capable card of 2006 ([direct3d9.md](../../common/x86/direct3d9.md)),
   and D3DX9's 12 that need it: its textures, on the DDS reader, and its
   effects, read for their parameters and techniques with no shader
   compiled ([d3dx9.md](../../common/x86/d3dx9.md#effects)). On them the
   start reads all 36 effects and 146 textures, makes its device, plays
   the five logo movies and reaches the main menu, about 700 million
   instructions in, drawing it on and on to the probe's limit
   ([running.md](systems/running.md#loading-and-starting-the-program)).
   **The gate's first measurement** (December 2026, 1.0, the probe with
   the JIT, on a four-core 2.30 GHz Xeon): 145 million instructions a
   second over the first 4 billion, movies and loading included, 186 to
   194 million over 16 billion (two runs); the menu takes 0.93 million instructions a
   frame, all threads', so about 200 frames a second of the host's time.
   (By the probe's clock, 50,000 instructions a millisecond, that is 54
   frames a second; whether the program waits on that clock there isn't
   traced.) So the gate's 60 at the menu is met on the recording device
   on one machine *(confirmed)*; what the renderer's draws will cost is
   phase 7's to measure. Then `reluva-tool stlegacy run`, which plays
   the program by the host's clock with no window, its input from a
   script, and says how far it got, how fast, and how much of the time
   was the program's own code, sampled; shared, the script
   ([windows.md](../../common/x86/windows.md#input-by-a-script)) and the
   sampler ([cpu.md](../../common/x86/cpu.md#where-the-time-goes)), and
   two small fixes it needed on the way: a full-screen Direct3D 9
   device's window covering the display, and MSVCR71's `FILE` holding
   its number. On them it skips the logo movies, begins the campaign
   and plays `STL12`, and starts a skirmish
   ([running.md](systems/running.md#running-it-by-a-script)); the
   measurements are under [The gate](#the-gate). Then the busiest
   skirmish: no map the skirmish lists takes more than four players, so
   four fleets, the player's and three hard AI's, on `pccestus.sol`, set
   up by a script that steers on the instruction clock and times by the
   host's from the launch (`-host-clock-at`), with `-draws` to see where
   the clicks go; played in the game-files test's `skirmish` step, and
   timed on each release (under [The gate](#the-gate)).
5. **Readers and the data viewer** (done, [systems/viewer.md](systems/viewer.md)), as far as the way chosen needs them,
   and for the viewer either way. Shared: an XML reader. The engine's
   own: `db.pak` and ODF (includes, first key wins, the pak over loose
   files), the C-like headers, `config.cfg`, the CSV tables, `.spr`
   sprite tables, `.sol` maps, and M3D models (versions 1.4 to 2.06 and
   the chunk files). Then `reluva-tool stlegacy` commands that list and
   check every file of each kind, and viewer pages: models (their node
   tree, LODs and hardpoints), textures, sprites and fonts, sounds and
   music, movies, ODFs and maps. Each unsupported case is documented and
   tested. Done, the text-like data: shared, an XML reader
   ([xml.md](../../common/xml.md)), which reads all 73 of the game's
   files in each release; the engine's own, `db.pak`
   ([pak.md](formats/pak.md)), whose 1,683 entries all read, the 1,670
   with a loose file rebuilt from it byte for byte; ODF
   ([odf.md](formats/odf.md)), every one of the 1,670 files and 25
   interface configurations read, and the 1,681 objects by name, the pak
   winning (as 0x62c2c0 has it) and the same keys from the loose files
   alone; the C-like settings ([c-headers.md](formats/c-headers.md)), 16
   files; `config.cfg` ([config-cfg.md](formats/config-cfg.md)); the
   sound database's headers and tables ([database.md](formats/database.md)),
   11,274 rows; and the install as the program finds its files, the file
   system's order and the item cache's, the first folder winning
   ([game-files.md](systems/game-files.md#where-the-program-finds-a-file)).
   `reluva-tool stlegacy pak`, `odf`, `xml`, `headers`, `config` and
   `tables` check every file, in the game-files test's `data` step. Done
   too, the sprite tables, maps and models: the 49 `.spr` files
   ([spr.md](formats/spr.md)), and the program's loads of them, their
   textures found as the program finds one (843, 2 not); the 66 maps
   ([sol.md](formats/sol.md)), their description, nine start slots, game
   type, settings and 6,553 objects, every object's definition found,
   the objects' class parts kept unread; and M3D ([m3d.md](formats/m3d.md)),
   297 of the 308 models (versions 1.4 to 2.06; 8 older that the program
   refuses, 3 it would read past the end of) and all 895 chunk files,
   their node trees, meshes, levels of detail and hardpoints, the BSP
   trees counted. `reluva-tool stlegacy spr`, `maps` and `models` check
   every file, in the game-files test's `assets` step. Done last, the
   viewer's pages: models, chunks, textures, sprites, fonts, sounds,
   music, movies, ODFs and maps, with the shared model display, DDS,
   sound and Bink decoders (no new decoder was needed); each page opens
   every file of its kind in each release, all shown but the 11 models,
   2 sprites and 1 font whose files are missing or refused, in the
   game-files test's `viewer` step.
6. **Import from the DVD and the patches** (done). Shared readers: compound
   files (OLE), Windows Installer tables (`File`, `Component`,
   `Directory`, `Media`, `MsiFileHash`), and Microsoft cabinets, sets
   across volumes included, with MSZIP on the existing `inflateMore`
   (the DVD's) and a new LZX decoder (the patches'). Each patch is an
   InstallShield 11 launcher whose packed files hold an MSI with its
   cabinet inside, so the launcher's files need a reader too. With them,
   *Import Game...* from the DVD (a drive, a folder or the ISO) into one
   folder, a cabinet's folders unpacked in order straight to disk; the patches as `addToImport`, reported as
   `addons`; *Verify Game Files* from `MsiFileHash`.
   - **Slice 1, the DVD** (done): the shared readers of
     [compound files](../../common/compound-file.md),
     [Windows Installer databases](../../common/msi.md) and
     [cabinets](../../common/cabinet.md) (MSZIP; the DVD has no LZX), and
     `ImportPlan::cabinetSet` (`src/common/detection.h`), which unpacks a
     set's files straight to the game's folder as an import runs.
     *Import Game...* from the DVD, a folder of its files or its image
     lays out the setup's files as the setup installs them, `DirectX/`
     left out: from the DVD's image, the 1.0 install's 14,489 other files
     byte for byte, in about a minute and a half
     ([game-files.md](systems/game-files.md#importing-it)); checked by
     the `stlegacy-disc` game-files test's `import` step.
   - **Slice 2, the patches and verify** (done): the shared readers of
     [LZX](../../common/lzx.md) (the cabinet reader's LZX folders, its
     points the two published accounts disagree on settled by the
     patches' data) and [InstallShield 11
     launchers](../../common/installshield-launcher.md) (the files'
     obscuring worked out from the data alone), and cabinets held in
     memory, as a database's stream is. The patches as `addToImport`,
     1.1, 1.2 or both, over the DVD's files, an install's or an imported
     game's, reported as `addons`: 1.0's install or DVD with them is
     byte for byte the patched folders
     ([game-files.md](systems/game-files.md#patches)). *Verify Game Files*
     by a table of every release's files built in, 32 bits of each path's
     MD5 and of its contents' (`MsiFileHash`'s, and the cabinets' for the
     files it has none for), 262 KB: names would be the game's list of
     files, and three times the size
     ([game-files.md](systems/game-files.md#checking-it)). Checked by the
     `stlegacy-patches` game-files test.
7. **The renderer** (done), needed either way: `gfx::Renderer3D`
   (`src/graphics/gfx3d.h`) extended, as a shared decision of its own
   ([renderer3d-plan.md](../../renderer3d-plan.md)) beside
   [graphics-audio-plan.md](../../graphics-audio-plan.md). It
   needs several textures a draw, tangent frames, compressed, cube and
   volume textures, render targets and full-screen passes, and shader
   programs an engine provides. Then the game's 36 effects, written again
   as Reluva's own shaders from what the shipped HLSL computes: first the
   techniques the lowest Graphics Detail picks, then the rest, and the
   effects 1.2 replaces in their 1.2 form as well.
   - **Slice 1, the survey, the design and the first extensions** (done):
     the effects surveyed pass by pass on 1.0, 1.1 and 1.2
     ([research/effects.md](research/effects.md)): at most four textures a
     pass, tangents in 32 of 113, five full-screen passes into the
     program's render targets at every level, and 11 of the 34 techniques
     Low draws with on `ps_2_0`. The design, shared
     ([renderer3d-plan.md](../../renderer3d-plan.md)), and its phase 1:
     texture stages with Direct3D's operations, render targets, full-screen
     passes and copies of what's drawn, in `gfx3d.h` and the SDL backend,
     checked on Mesa's software Vulkan by `common.unit.renderer3d` and the
     render check's third frame, every engine drawing as before.
   - **Slice 2, textures in more forms** (done): DDS's DXT1, DXT3 and
     DXT5 straight to the GPU as BC1 to BC3 (decoded by the shared decoder
     where a device hasn't them), cube and volume textures sampled by the
     texture stages, wrap, clamp and mirror on each axis, and float render
     targets for the shadow map ([phase 2](../../renderer3d-plan.md#phases)
     of the design); the DDS reader there was gives a file as a texture.
     Every one of the 3,307 `.dds` files of each release reads as one
     (`stlegacy textures`, in the game-files test's assets step): 2D
     3,274, cube 4, volume 29; DXT5 1,737, DXT1 1,311 (594 with its
     one-bit alpha), DXT3 35, A8R8G8B8 115, X8R8G8B8 109; none refused.
     Checked on Mesa's software Vulkan by `common.unit.renderer3d` and the
     render check's fourth frame, every engine drawing as before.
   - **Slice 3, tangent frames and programs** (done): the design's phases
     3 and 4 ([renderer3d-plan.md](../../renderer3d-plan.md#phases)):
     tangent frames in a stream of their own, worked out where a mesh has
     none (the chunk database's never do, though 11,090 of its 29,370 face
     groups name a normal map; every model's mesh with one stores them);
     programs an engine gives, checked against their SPIR-V, with their
     uniforms, samplers of each type, render targets and multisampling; a
     stencil function of a draw's own for the two `Stencil*ScreenGeometry`
     effects; and the shared script that builds every folder's shaders.
     Legacy's first program, the bump program (`render/programs.h`,
     `shaders/`), lights a surface by a normal map, diffuse and specular,
     as Reluva's own, not yet any technique's. Checked on Mesa's software
     Vulkan by `common.unit.renderer3d`, `stlegacy.unit.render` and the
     render check's fifth frame, every engine drawing as before.
   - **Slice 4, Low** (done): the 34 techniques Low draws with, as 12
     programs of Reluva's own in GLSL (`shaders/`: `FixedDiffuse`'s six
     effects by Direct3D 9's fixed-function lighting, from its published
     equations, among them), in a table of the 36 effects
     (`render/effects.h`) with each pass's states, textures and program,
     the passes and lights chosen as 0x567bc0 and 0x567d40 choose them,
     and the parameters by the game's semantics (0x566970's table); the
     render targets of 0x565470 and the post-process chain after the
     scene (0x564380 to 0x564939: the screen's copy, the new glows, the
     bloom; `render/post.h`) ([systems/effects.md](systems/effects.md)).
     `stlegacy effects` holds every effect file of 1.0, 1.1 and 1.2
     against the table (all 36 match: 34 with passes, 43 passes, 611
     states, 60 textures), and the viewer's Models page draws every model
     through its effects on the GPU (297 of 308, as in software). Checked
     on Mesa's software Vulkan by `stlegacy.unit.effects`, each program
     against what its effect computes worked out in the test, and the
     game-files test's `effects` and `gpu` steps.
   - **Slice 5, the rest** (done): Medium, High and Very High's
     techniques: the 18 more some level picks (59 in the table with
     Low's, and those a `ps_2_0` card picks), drawn by six programs more
     (18 in all: `bump_lit`, `pixel_lit`, `prelight`, `distort` for the
     screen copy's distortions, `motion_blur`, `bink`), the technique
     chosen as 0x567050 chooses it on cards with `ps_2_b`, `ps_2_0` and
     less, the states of a draw's passes kept as `D3DXFX_DONOTSAVESTATE`
     keeps them (0x568637); the shadow map (0x580080 to 0x583440: its
     size by Graphics Detail and the object's size on the screen, its
     `R32F` target, the light's orthographic view, `ZWrite`'s pass and
     the lit passes' four-texel lookup; `render/shadow.h`); 1.2's
     post-process effects' second, empty, techniques, which a card below
     `ps_2_0` picks, in the table and the chain; the semantic table's
     order put right ([systems/effects.md](systems/effects.md)).
     `stlegacy effects` holds every level's choice on each kind of card
     against the table for 1.0, 1.1 and 1.2 (all 36 match; Medium's to
     Very High's 36 with passes, 50 passes, 242 states, 103 textures);
     the viewer's Models and Chunks pages draw through the effects at a
     Graphics Detail chosen (G, `-detail`), the models with shadow maps;
     `stlegacy bench` measures a page's frames at each level (on
     lavapipe, the first 20 models: 439 draws a frame of them at Low, 509
     at Medium and up with 20 shadow maps, frames of 105 to 114 ms).
     Checked on Mesa's software Vulkan by `stlegacy.unit.effects` (each
     new program against what its effect computes worked out in the
     test, each level's choice, the shadow map over a scene made up, the
     chain below `ps_2_0`) and the game-files test's `effects` and `gpu`
     steps (every model at Low and Very High, every chunk file at Very
     High).
   - **Slice 6, a map's scene** (done): a map's objects placed as the
     program places them (0x486a90 and 0x4c7d00: the transform, `pos` its
     translation, the world's extent and its rescaling flag traced), its
     lights as the definition loader makes them (`dlight`,
     `ambientlight` and `pointLightColor`, 0x4c8cc0 to 0x4c8e72) and each
     draw given the nearest three as 0x56a4f0 ranks them, the scene's
     ambient in the material's (0x56a110; `render/lights.h`); the shadow
     maps' casters as 0x581100 and 0x580eb0 choose them, every object in
     the light's box but the receiver (`render/shadow.h`); the states a
     draw's passes leave kept into the next draws (`EffectStates`: the
     effect manager's eleven set again before each draw, 0x566eb0, and
     the stencil's others kept); the viewer on a `ps_2_0` card's
     techniques and less (P, `-shaders`); and the Maps page through the
     effects, each object's model in its place, lit by the map's lights
     and shadowed by the others ([systems/scene.md](systems/scene.md)).
     The slice-5 claim that nothing sets the specular lookup was wrong:
     0x56a2e5 sets it from a table not traced. Checked on Mesa's software
     Vulkan by `stlegacy.unit.effects` (the states from draw to draw,
     cloaking's left behind among them; the lights; the casters, and a
     map of two casters against what's worked out in the test; a
     `ps_2_0` card's technique drawn) and the game-files test's `gpu`
     step (every map at Very High, one among its objects with their
     shadow maps, every chunk file on a `ps_2_0` card).

     **Left after phase 7**, none of it needed by the native engine's
     first mission, so none blocking phase 8: which of the scene's lights
     casts the shadows, which objects the program lets cast and receive
     (its class tests, 0x580230 and 0x5801c0), the level of detail a
     map's object is drawn at, what gives a map's light colours to its
     lights and the specular lookup's texture. The viewer draws each by
     a stand-in ([systems/scene.md](systems/scene.md#not-as-the-game-does-it));
     the native engine traces them as it makes the objects' classes.
     Phase 8 is next.
8. **The game**, by the way the gate chose (A):
   - **B, hosted** (not chosen): the Direct3D 9 stand-in drawing through phase 7. Its
     sound goes through DirectSound 3D on the mixer, and its input comes
     from DirectInput 8 keys, mouse and pad. Its saves go in the player's
     save folder (`My Documents\STLSave`), with its settings
     (`myconfig.cfg`, read by a bare name from a folder not yet traced) and
     the registry's `ProductLanguage`.
   - **A, native:** the engine written natively: objects from ODF, ship
     systems, weapons, AI, the camera, the shell and HUD from XML. The
     mission DLLs run hosted through a native `ScriptInterface`, as
     Elite Force's game DLLs are
     ([single-player.md](../idtech3/games/stvef/systems/single-player.md)).

   Gate either way: campaign mission 1 (`STL12`) played to its end.

   In slices ([Phase 8 in slices](#phase-8-in-slices)). **Slice 1, the
   skeleton, is done** (December 2026): STL12's map made into the world,
   its DLLs started against the native interface and its rules run a
   cycle at a time, the scene drawn
   ([systems/native-game.md](systems/native-game.md)). **Slice 2, the
   objects' state, is done** (December 2026): the queries' slots
   answered from the world's objects, and the hosted program's trace of
   the interface, which the native game is compared with call by call.
   **Slice 3, movement, is done** (December 2026): the models' centres
   and scales, the AI's paths, crafts flown along them by the missions'
   orders, objects placed and turned, and the cinematic's camera shot
   until it is done; STL12's opening plays past its shuttle's arrival.
   **Slice 3b, the program's flight, is done** (December 2026): the AI's
   steering, the smooth control and the engines' figures, from the
   definitions; STL12's shuttle flies the program's path to within 1.25
   units until its warp. **Slice 3c, the warp, is done** (December
   2026): the craft's radius, the warp's asking, inhibit, start, stop
   and stages, as the program has them; STL12's shuttle keeps within
   0.111 units of the program's through its warp; the key maps read, and
   the player's ship flown by their keys, Reluva's own way. **Slice 4,
   spawning, teams and death, is done** (December 2026): the program's
   id table, objects spawned at a path's point, the second team, a
   craft moved to another team, its throttle, and the removed deleted
   by the cycle's world's part; STL12's every object is the program's at
   the same passes through its opening, but its ambush isn't reached by
   the hosted run (below).
9. **The whole game**: every mission, skirmish mode and shell screen; the
   autosave, the campaign's state and the profiles, and multiplayer
   saves; the options; the game's own controls and the launcher's.
10. **Multiplayer** between copies of Reluva over Reluva's own protocol
    and meeting server (`src/common/meeting.h`). GameSpy and DirectPlay 8
    aren't spoken. How (a stand-in for `NetworkManager.dll`'s `Lobby`
    interface, or for DirectPlay 8 under it) is decided then.
11. **The launcher checklist and a playthrough**: every item of the
    [checklist](../../launcher-integration.md#checklist); the basic engine
    test on a small made-up install; the game-files test with a scripted
    route; the whole campaign played by a person and compared with
    recordings of the original.

### Two ways to play it

| | A: a native engine, the missions hosted | B: the retail program hosted |
|---|---|---|
| What runs | Reluva's own engine; the 38 mission DLLs in the x86 interpreter | `Legacy.exe`, `NetworkManager.dll` and the mission DLLs in the x86 interpreter |
| What Reluva writes | The whole engine, from reverse engineering about 2.6 MB of compiled C++, a third of it interface and renderer; the 243 entry points the missions call (225 of the interface's slots, 18 of its small classes'), with what each pops known; and the game's side they ask about | Stand-ins: Direct3D 9, the part of D3DX9 it uses (23 functions, effects among them), MSVCP71 (145 functions over both files), DirectPlay 8 and its Voice for network play, `binkw32.dll`'s ten functions, and 17 Windows and C runtime calls, 3 of them the map editor's, now there: 195 functions, by loading it ([running.md](systems/running.md#what-this-sizes)) |
| Shared with other games | The renderer's extensions | All the stand-ins: every Direct3D 9 game of the time needs them |
| Speed | Native | Unknown: the reason for the gate. The game asks for a 2.66 GHz Pentium 4 |
| Plays as the original | As far as the reverse engineering is right | By construction, its rules, AI, interface, saves and lockstep included |
| Either way | Detection and import (phases 2 and 6), the probes (phase 3), the readers and viewer (phase 5), the effects rewritten as Reluva's shaders (phase 7) | |

LEGO Island's plan judged a native rewrite of 1.1 MB of compiled C++ to
take years ([PLAN.md](../legoisland/PLAN.md#decisions)). This program is
more than twice that, so B is the way to try first. A stays open behind
the gate, and every phase but 4 and 8 serves both.

### The gate

After phase 4, B is chosen when, with the recording device and the JIT
on a four-core machine of today:

- the program reaches the main menu and keeps up a smooth 60 frames a
  second there;
- it loads `STL12` and the busiest skirmish map, eight fleets (the most
  a map offered by the skirmish takes is four), and runs them at 30 frames a second or more, with the time its own code takes
  measured apart from the stand-ins';
- the stand-ins it asked for on the way are listed, and none is a
  project larger than the Direct3D 9 device itself.

Otherwise A, with phase 3's mission host grown into the one the
missions run on.

**Where it stands** (December 2026; 1.0, Reluva's Release build with the
JIT on a four-core 2.30 GHz Xeon with 15 GB; the recording device, so
nothing drawn; one run each by the host's clock; `reluva-tool stlegacy
run`, [running.md](systems/running.md#running-it-by-a-script)). No
choice is made here; the measurements say:

- **The menu:** 580 to 630 frames a second, waiting under 1% of the
  time, 55 to 63% in its own code *(confirmed)*, on one machine. The first
  line is met on the recording device.
- **`STL12`:** loaded from the main menu by clicks, and its first 100
  seconds (its opening scene) at 44 to 186 frames a second over 5-second
  windows, 74 to 78% of the time in its own code, 21 to 26% in the
  stand-ins *(confirmed)*, on one machine. Above 30 throughout, but how the
  rest of the mission runs, with the player's fleet in battle, isn't
  measured.
- **A skirmish:** `dmajilon.sol`, the first map, as the setup screen opens,
  which has the player's fleet alone *(inferred)*: 56 frames a second
  falling to 22 over its first 50 seconds as its draws grow from 268 to
  860 a frame, 74 to 79% of the time in its own code. Below 30 already,
  with one fleet.
- **The busiest skirmish:** eight fleets can't be set up. Each map gives
  its number of players, and the skirmish offers 2 up to it; every map
  of the deathmatch and co-op wave lists says 4, and only the two escort
  maps, which the skirmish doesn't offer, say 7 *(confirmed, from the
  maps and the code)*. So four: `pccestus.sol`, the deathmatch list's
  busiest map (240 objects at the start), the player and three hard AI,
  13 ships' models loaded. Four runs, two on 1.0 and one each on 1.1 and
  1.2, on a four-core 2.60 GHz Xeon with 15 GB (Release build, JIT,
  recording device), each from the launch until the player's fleet was
  destroyed, 120 to 230 seconds of battle: 26.4, 35.5, 31.1 and 31.4
  frames a second on the mean, 14.5 to 51.7 over 10-second windows, and
  under 30 in about half the windows (40 of 70); 112 to 544 draws a
  frame, 74 to 88% of the time in the program's own code, 12 to 26% in
  the stand-ins *(confirmed)*. About 30 on the mean, below it for much of
  each battle, with no renderer yet; the two runs on 1.0 differed by a
  third, as the battle and the host's speed did.
- **The stand-ins:** nothing went unbound on any of these routes; the
  two fixes needed were small (a window moved, a `FILE`'s number).
  DirectPlay 8 for network play is still to come.

What's uncertain: the program's own code, not the stand-ins, takes three
quarters or more of a mission's time (21,000 to 70,000 instructions a
draw), so it's the interpreter's speed on the program's code that the
second line turns on; a renderer adds its own cost on top of these; one
machine, and few runs, by a clock that makes each battle go its own way;
and eight fleets aren't offered, so four, the busiest case there is, is
what was measured.

**The choice** (December 2026): A, a native engine with the missions
hosted. The busiest skirmish there is falls under the second line's 30
frames a second for much of its battle on the recording device, and
three quarters or more of that time is the program's own code under the
interpreter, which a renderer only adds to. Phase 3's mission host is
grown into the one the missions run on, and phase 8 is A's. The hosted
program stays as a probe: `reluva-tool stlegacy run` and the game-files
test's steps keep measuring and answering what the program does, as the
native engine's reference.

### Phase 8 in slices

STL12 is reached from the main menu (`ui/mainmenu.xml`, its *Campaign*
button), the campaign screen's *Start Campaign*, and a loading screen;
it is played on `hud/hud.xml`. Its map has 390 objects of 41
definitions in six classes; its DLLs make 144 variables, 134 rules and
179 subscriptions as they start, and its rules, actions and steps reach
80 of the interface's slots beyond the variables, getters and save
stream: each is listed with its method's address and the slice it is
planned for in
[native-game.md](systems/native-game.md#what-it-calls). Each slice ends
with STL12 played natively further than before, said by the game-files
test's `native` step, and its own unit tests.

| Slice | What | Its test |
|---|---|---|
| 1 (done) | The skeleton: the world from the map's objects by their definitions' class, the mission's DLLs hosted and started against a native interface, the missions' variables, timers, rules and scripts run as the program runs them (0x419380), a fixed 20 ms cycle, the scene drawn about the player's ship; `stlegacy play`, the same each run | Unit tests on a map and mission made up; the `native` step: STL12 for 3,000 cycles in counts |
| 2 (done) | The objects' state the missions ask of: the object table and its flags (0x485eb0; +0x18, +0x2b, +0x14f, +0x340), position, team, the teams' lists, the queries' slots (`+0x094`, `+0x0b8`, `+0x0c8`, `+0x0f0`, `+0x108`, `+0x138`, `+0x144`, `+0x14c`, `+0x150`, `+0x1d8`, `+0x21c`, `+0x350`, `+0x370`, `+0x3f4`, `+0x490`, `+0x604`, `+0x660`); the game's variables of the teams and the cineractive director's as the program has them by the first pass; a trace of the interface in one format from the hosted program (`stlegacy run -interface`, the JIT off) and the native game, and `stlegacy play -compare` | Unit tests on made-up objects; the `trace` step: STL12 compared call by call, 13,513 of 14,625 the same on 1.0, the first divergence movement's |
| 3 (done) | Movement: an object's position by its model's centre and scale (0x4c7b80, 0x4c83b0), the map's paths (0x406d30), orders along them and to an object (`+0x2b8`, `+0x2b4`), a craft's top speed (`+0x3e0`, `+0x3d4`), flown straight at each point at its speed; placing and facing (`+0x3a0`, `+0x3a4`, `+0x3b8`, `+0x3bc`); the teams' values (`+0x44c`), music and speech answered as nothing playing (`+0x4ac`, `+0x4d4`); the cinematic's camera shot (`+0x4f4`, `+0x524`) and its end (`isCineractiveDone`), drawn | Unit tests of a ship's motion worked by hand, the paths, the slots and the shot; the `trace` step: STL12's first divergence past its pass 354 on 1.0 and 1.2, at the first speech (`+0x4a8`), and on 1.1 at its pass 315, the shuttle's distance 0.0012 past the tolerance (3b's); the objects' places counted within 0.5 at passes 1 and each 50th to 400 |
| 3b (done) | The program's flight: the AI's steering by a point ahead on its path (0x441400, 0x43f050, 0x4c15e0), the smooth control's turns, curve, roll and bank and its speed (0x4bfd80, 0x4bf920, 0x4bf570, 0x4be7f0) from the physics definitions and config.cfg's engine settings, the engines' top speed, accelerations and rates worked out (0x484710 to 0x484e50), braking for a goal moved out of a planet's sphere (0x438130) | Unit tests of the approach, the engines, the steering's points, a turn, a climb, a curve and braking worked by hand from made-up figures; the `trace` step: 1.1's first divergence past 354 to its first speech (pass 451, `+0x4a8`), 1.0's and 1.2's kept (496, 474); the craft the program moved counted within 0.5 at the passes compared |
| 3c (done) | The warp: the AI asking past its limit (0x4a4770), the inhibit on its timer (0x4ac4b7, 0x4abfb0), its start, stop distance and stages (0x4b7810, 0x4b76e0, 0x4b7cc0); a craft's radius by its model's ellipsoid (0x4c83b0, 0x4c7ee0); the key maps (0x4cba30) and the player's ship flown by their keys, Reluva's own, in the game window and by a script for `stlegacy play -keys` | Unit tests of the warp, the radius, the inhibit, the key map and the keys worked by hand from made-up figures; the `trace` step: the shuttle within 0.5 at every compared pass through 366 to 404, the first divergences kept; the `native` step's flight by keys, by hash |
| 4 (done) | Spawning, teams and death: the program's id table (0x4855a0 to 0x485e70), `+0x358` at a spawn point (0x40c020, 0x40bf60), the teams' relations (`+0x44c`'s readers, 0x4802c0 to 0x4803c0), the second team field (`+0x0cc`, `+0x38c`, +0x130) and `+0x388`, `+0x3cc` (0x4847e0), `+0x658`; objects removed, deleted by the world's part (0x48c600), and gone from the object list, its team's and the id table the cycle they are removed in | Unit tests of the id table, spawns, teams, the throttle and the gone worked by hand; the `trace` step through STL12's opening to the mission's start: the first divergences kept (496, 451, 474), the objects spawned compared (none in the opening), and with `-hosted-speech` every object the program's at the same passes, the first divergence `+0x484` at 1,707, 1,440 and 1,561 |
| 4b (done) | Past the mission's start in the hosted run: the screens that hold the passes ([0x765c9c] from the objectives' and the messages' displays, 0x5253b0, 0x524ac0; the objectives' mode and the tutorial's dialogs pausing the game, 0x5490b0) and how a run gets past them (the objectives' Close; the options' tutorial off, 0x60aac2); the keys' way through the interface's modes to its commands (0x4cf490): F's highlighting and timer, the default order (0x4cf120), the context menu's scan (`doUse`, 0x4ce3f0, 0x5b6e70) and the use it records (0x48a270), which `+0x604` reads, answered natively with `+0x608` and `+0x60c`; Q's warp; input scripts' `hold` and `release`; `stlegacy play -tutorial off` | Unit tests of the use and its record, and of a key held through a click; the `trace` step: STL12 played by script from the menu through the scan to the ambush on each release, the program's three ambushers spawned at pass 3,781, 3,279 and 3,483, none natively (below); the first divergences kept (495 for 1.0's speech a pass earlier in this run, 451, 474), with `-hosted-speech` `+0x484` at 1,705, 1,440 and 1,561 |
| 4c (done) | The player's commands and the HUD's calls STL12 makes past its start: the free camera turned by the pointer (measured, 0.2532° a display pixel), the crosshair's pick (0x547070, cfg_CameraFOV, the reticle radius), F's timer, the default command's order of type 0x1c and its goal (0x4cf120, 0x4468f2), the context menu laid out from its own file at run time and its Scan, Q's order of type 0x22; `+0x218`, `+0x328`, `+0x458`, `+0x464`, `+0x484`, `+0x5f4`, `+0x5f8` answered; the hosted run's inputs in its trace (`InputScript::onInput`) and replayed at their passes by `stlegacy play -compare` | Unit tests of the boxes, the camera's turn, the pick, the timer, the goals, the menu and the commands given, worked by hand from made-up figures; the `trace` step: the first divergences without the speech kept (495, 451, 474), with it past the HUD and the scan to 3,781 on 1.0 (the ambush's trigger), 2,906 on 1.1 and 3,115 on 1.2 (the scan a pass late); still no ambusher natively (below) |
| 4d (done) | The player's ship after the commands: the orbit the default command orders of a planet (type 0x16, not 0x1c as 4c read it; the AI's mode 0x34, 0x440e20, 0x4431d0), the planets' turning that picks its way round (0x4b8c90), the map's extent by axis (0x4829d0), the control's speed held to what is asked (0x4c0670); the warp held near a planet every pass (0x4a8560, 0x4a80c0) and Q's warp to a point 80,000 ahead (0x540380, 0x41cf90); the flight interface choosing the player's ship and stopping it as the objectives' screen goes (0x53fb60, 0x4da2b0, 0x4dc4e0), `+0x52c`; each input recorded where the program takes it (`Win32Process::inputTaken`: a message removed, a DirectInput device read) and the native interface's step before the missions' pass; the planets' turning in the hosted trace (`spin`) for a comparison | Unit tests of the orbit, the speed's hold, the extent, the warp's hold near a planet, the turning, the ship chosen, the warp key's point and the inputs taken, worked by hand from made-up figures; the `trace` step: the first divergences without the speech kept (495, 451, 474), with it to the ambush on every release (`+0x108` at 3,781, 3,279 and 3,483), the three ambushers spawned natively with the program's ids, definitions and places, but 16, 7 and 16 passes late (below) |
| 4e (done) | The ship's way through the orbit and the warp, the program's: the orbit's angle, force and map edge and the planets' chance of turning backwards from `RTS_CFG.h` (0x736c0c, 0x736c14, 0x736c30, 0x73a950), not the program's data; a craft with no order levelling and stopping (0x4c0445, 0x4c05c2, 0x4b7430); a path's or point's order done near its goal (0x43f4e0) and a new order's first pass on the old way (0x448d81); the warp key's point at the order; the hold near a planet in three dimensions (0x4a80c0); config.cfg's numbers as LConfig makes them (0x671700); the axes squared as floats (0x59eae0, 0x4083c0) | Unit tests of the rules read, the orbit by them, a path's order done, the idle control, the check near a planet and the numbers, worked by hand from made-up figures; the `trace` step: the first divergences without the speech kept (495, 451, 474), with it to the ambush (`+0x3dc` at 3,781, 3,279 and 3,483), the three ambushers spawned natively at the program's passes with its ids, definitions, states and places (within 0.021); the ship within 0.5 at every pass to 3,780 on 1.0, on 1.1 and 1.2 to 3,218 and 3,444 (below) |
| 5 (done) | Weapons and damage: a craft's systems, hull and shields by its definition (0x4900e0, 0x48f580, 0x488b50), a hit taken as Craft's +0xd4 takes it (0x4aaf40: the player's team's modifiers, the shields and their bleed, the plating, the weapons' modifiers, a random system's share, the hull), the program's random numbers (0x62eaf0), the shields' recharge and the repair (0x48f980, 0x4aa5c0), death, dying and the explosion's three seconds before removal (0x4ae260, 0x4a9400 to 0x4a97b0), the teams' damage flags (`+0x5fc`, [0x766b50]), the strengths every 200th pass (0x4036c0); the weapons' definitions read and fired by Reluva's rules, the player's by F's target and the left button; `+0x174`, `+0x178`, `+0x180`, `+0x1b0`, `+0x5e4`, `+0x5e8`, `+0x618`, `+0x3dc` answered | Unit tests of the generator, the systems, hits with their draws, the recharge, the repair, the weapons' damage and a made-up duel to its removal, worked by hand; the `native` step's duel by a hash of its hits; the `trace` step: STL12's ambush fought by script to an ambusher's death, its hits given natively (`-hosted-hits`) and compared with the deaths and hulls (below) |
| 6 (partial) | AI, the attack: the order to attack (`+0x26c`, the player's F on an enemy's craft, 0x445b40), its manoeuvre drawn (0x4429c0), the flyby (0x4445e0, 0x4433c0) and the cloverleaf (0x445150, 0x444790), the AI's reckoning of its weapons' and sensors' reach (0x492380, 0x6350a0, 0x48f400); the AI's craft firing at what it attacks, no more beams at once than `numberOfPhaserBeams`, the special weapons not fired, the hits weighed by the weapons' level; `+0x288`, `+0x2a4`, `+0x2ac`, `+0x2bc`, `+0x1a0` answered; the AI's draws in the hosted trace, given natively by `-hosted-draws`; F's pick taken anew with the pass's pointer moves | Unit tests of the reaches, the manoeuvre's draw, the flyby, the cloverleaf, the settings, the draws' lines, an attack in the world and the beams' limit, worked by hand; the `trace` step: STL12's ambush fought by the native AI and weapons, the AI's draws given (`ai-damage`) and not (`own-damage`) |
| 6b (partial) | How the AI chooses and fires its weapons: the attack's fire (0x443850, vfunc +0x13c into 0x4a6c30), the choice on a drawn time (0x4a6a40, 0x4ac494), the phasers' beams and pulses fired (0x493e60, 0x4937a0) and the pulses fired on each pass (0x493ce9); a pulse cannon's reach with both radii (0x635270), its wait and the draw each shot adds (0x635042, 0x636600, 0x63a640), its shots always at its target (0x6311e0); a pulse's whole damage; the weapons' level where the program weighs it (0x5d78f0); the weapons' draws in the hosted trace (`draw weapons`, `choice`, `shot`) and given by `-hosted-draws`; the weapons fired after the craft's flight | Unit tests of the reach, the wait, the delay, the choice's time, a shot's way, the draws' lines and a pulse cannon fired in a made-up world, worked by hand; the `trace` step: STL12's ambush fought by the native AI and weapons, the draws given (`ai-damage`) and not (`own-damage`) |
| 6c (partial) | The weapons system's energy (+0x8c: 0x4939a0, restored by 0x492600, spent by each pulse, 0x4927c0; the AI's and the player's thresholds to fire, 0x493e60, 0x4937a0); the beams (the `Phaser` ordnance: made at the shot, 0x5e0a70, held while the system's beams are, hitting each pass, 0x5e0670, 0x5d32c0, for 0.4 of their damage on a craft, 0x5d36f3, by their seconds held and the distance over the reach, 0x5e0b50; `BEAM_MISS_LIFETIME` a miss's, never a cannon's); the player's fire key a press firing the phasers once, the next cycle, after the weapons' steps (0x4a6c30); the hardpoints' arcs (`weaponHardpoints<n>`, 0x637238, 0x635270, 0x635120, 0x439c30) from the model's nodes; 0x445240 traced 1 through the ambush's first 280 passes | STL12's ambush fought by the AI against a scripted player, its hits, deaths and hulls near the program's |
| 6d (partial) | The flight under the attack: the world's step in the program's order, every AI steering and choosing its weapons before any craft flies (0x404de0), then each craft's flight, recharge and weapons system the newest first (0x48d4b0, 0x4ac1e0), the repairs and the weapons' steps after (0x4aa5c0, 0x637b50); the flyby steered straight for its goal (0x4401be, [0x763aa0] clear); an attack's weapons chosen before its manoeuvre's flight (0x443850 before 0x445890); the engines' figures by their system's health (0x484710); a weapon's seconds quickened by the craft's power to its weapons and `weaponRateBoost` (0x634f30); each craft's flight in the trace (`flight`, `-flight`) and compared (`compare flight`) | STL12's ambush fought by the AI against a scripted player, its hits, deaths and hulls near the program's |
| 6e | AI, the rest: the control's curve in the program's floats (0x4beef0, 0x4bee30) with the rest of its step's (the bank, 0x4c0159, 0x4c0275), so a bend near nothing has the program's sign; the Enterprise's velocity 5e-5 of a radian off its heading at warp on 1.1 and 1.2; a pulse's aim and meeting its target (0x635a00, 0x5d76f0); the flyby's pause from 4,600 to 5,400 on 1.0 (0x445240); the torpedoes' choice (0x4a6a40 past 0x4a6ad4, 0x492a10, 0x48f940), flight and aim, energy (+0x64, +0x9d, +0x9e) and a launcher's hit draw (0x634530), and the draws to follow on 1.1 and 1.2 at their return sites; a blocked shot (vfunc +0x54), a bank holding a beam fired again, the key's CeasePrimary; the circle and the chase (0x443020, 0x4428a0, 0x448330, 0x4423b0); waiting, finding targets and retreating (0x447a60, 0x444bd0); the orders of type 0x1c and 0x22 and the commands' other orders; `+0x1bc`, `+0x304`, `+0x2a8` and the cloak's effects; `+0x288`'s flag (+0x28, 0x4443ed); `+0x43c` with the direct control; going round craft, starbases and moving planets (0x48b5b0), a path's end (0x441897), a stopped warp's orders (0x4a7d32); the asteroids' drift and the idle craft's nudges; `planet_nothing`'s turning scale; RTS_CFG.h's AI figures; the program's speed falling at warp (4e's) | STL12's ambush fought by the AI against a scripted player, its hits, deaths and hulls near the program's |
| 7 (partial) | The camera and cinematics: the cineractive director (0x620170, its update 0x620720): its four tracks, the Hermite curve along a path (0x61fc00, 0x61f480), `+0x524`'s one pace (0x621ba0, 0x620460: `yayapath` done at 2.62), the camera it makes (0x61f950, 0x59ec10) and the script it holds; `+0x4dc`, `+0x52c`, `+0x4f4`, `+0x504`, `+0x4e4`, `+0x524` answered; the fade (0x798b80: `+0x484`, `+0x488`, `+0x48c`); `+0x4d8` found the sound's; no letterbox; the camera in the trace each pass (`camera`) and compared (`compare camera`) | STL12's cinematics run to their end, in counts: every cinematic and shot started and ended at the program's pass, the director's eye against the program's |
| 7b (partial) | The game camera (`CameraMode`, 0x52c8d0): placed from the player's ship free and at an object (0x52b070, 0x52b1b0), turned by the pointer (0x52c5a0, 0x52ad10), its modes set (0x52c130, 0x52a890) and smoothed frame by frame (0x52b9a0 with 0x52a670), from ui/controls.xml's GameCamera and its Setup events and the ship's `cameraRadiusScale` and `pivotRadiusScale`, free, at the context menu's object and at the ship's target, between the cinematics, drawn, and the crosshair picking at its middle; its mode, frames and their seconds, angles, object and ship in the trace (`camera`) and its rule run on the hosted program's own inputs (`compare camera`) | The chase camera's place and aim within 0.5 and 0.001 of the program's between STL12's cinematics, in counts: on the program's own inputs all but the shaking's passes; natively up to the native flight's parting |
| 7c | The camera, the rest: the game camera's shaking on hits (0x52a4c0, 0x52a7f0, 0x529fc0 and its generator at 0x7d270c; the HUD's MODE_CAMERA_SHAKE); the context menu's camera at the program's pass; the snap, pause and strategic modes, the keys' and pad's turning and the options' sensitivity read; what `+0x4dc` and `+0x52c` do to the teams (+0x12a), the crafts (0x4ae040), [0x7a413c]+5 and the interface's chosen objects; a skip (Escape, `isCineractiveCancel`); the following track (mode 4, 0x61ff4c) and the director's other slots, which STL12 doesn't call (`+0x4e0`, `+0x4e8` to `+0x4f0`, `+0x4f8` to `+0x500`, `+0x508` and on); the fade drawn, by frames | The chase camera within 0.5 and 0.001 of the program's at every pass between STL12's cinematics on the program's own inputs, and natively as far as the native flight is the program's (6e) |
| 8 | Sound: voices (`+0x4a8`), music (`+0x4ac`, `+0x4c4`), effects, on the mixer | Counts of what is played, by name hash |
| 9 | The HUD from `hud/hud.xml`: interface elements (`+0x600`), titles and messages (`+0x328` to `+0x338`), objectives (`+0x464` to `+0x470`), trackers (`+0x5f4` to `+0x5fc`), targeting; the flight's keys through the interface's events (0x544ef0, 0x547d70) | The HUD's pages drawn by `stlegacy play -png`, element counts in the record |
| 10 | The shell to STL12 and back: the logo movies, the main menu, the campaign screen, the loading screen, the mission's end (`+0x524`, `+0x620`, `+0x644`, `+0x660`), the campaign's state | A script from the main menu to the mission and back |
| 11 | The gate: STL12 played to its end, by a script and by a person, against recordings of the original | The `native` step plays STL12 to its end by a script |

The order is by what the mission waits on: with nothing answered, it
waits on whether its objects are there (`+0x144`), so their state comes
first, then what moves them; the HUD and the shell need the rest to be
seen. Risks: an answer a little wrong makes a mission wait for ever
without a fault, so slice 2's comparison with the hosted program is
what the later slices lean on; the simulation's order inside the
world's part of the cycle isn't traced yet, and STL12's ambush needs
weapons and AI both (slices 5 and 6) before it can end; and the
single player's variable cycle (frame time, 1 to 200 ms) against the
native game's fixed one may change how a mission's timers fall. The
comparison takes the hosted cycle's seconds pass by pass, so the trace
compares answers, not timing; a later slice's trace may need a longer
run (`data/runs/stl12-trace.txt`) as the native game gets further.

Slice 7b is partial: the game camera between the cinematics is the
program's rule, but natively it is the program's only until the
native flight parts from it, so the gate is met on the program's own
inputs only, not natively. The game camera (0x52c8d0) is followed from
the code: placed from the player's ship free and at an object
(0x52b070, 0x52b1b0), turned by the pointer by 0.008 times the
options' sensitivity and 0.0005 a pixel (0x52c5a0, 0x52ad10), its
modes set (0x52c130, 0x52a890) and smoothed frame by frame (0x52b9a0
with 0x52a670), the pivot's own smoothing out of reach in these modes,
from ui/controls.xml's settings and the ship's `cameraRadiusScale` and
`pivotRadiusScale` ([systems/camera.md](systems/camera.md#the-chase-camera)).
The trace has its mode, each frame's seconds, angles, object and ship
at each pass, and `compare camera` compares it natively (given the
hosted run's frames and seconds) and by its rule on the hosted
program's own inputs: on those, 6,848 of 6,857 chasing passes are
within 0.5 and 0.001 on 1.0, 6,861 of 6,882 on 1.1 and 6,537 of 6,543
on 1.2, each miss within 5 passes of a hit on the player's ship, its
shaking not made. Natively 1,322, 1,176 and 1,221 are within: nearly
all those before the ambusher becomes the target, and none after, the
Enterprise's flight parting from the program's at the ambush (6e).
The crosshair picks from the game camera's view, and `stlegacy play`
draws it. The shaking, the context menu's camera two passes early and
the rest of the camera and the cinematics' effects go to 7c.

Slice 7 is partial: the cinematics' camera is the program's, but the
chase camera between them isn't, so the gate is met for the cinematics
only. The cineractive director is followed from the code and probed
through STL12's opening on 1.0: its four tracks, the eye along a path
as a Hermite curve (within 0.014 of the probe's), `+0x524`'s flag as
the eye's path gone along at its first leg's pace, which is why
`yayapath` is done at a sum of 2.62 rather than 3, the frame it looks
by and the script it holds until its tracks are done
([systems/camera.md](systems/camera.md)). The slots that drive it are
answered, the fade is kept, `+0x4d8` is the sound's, and the program
draws no letterbox. Each pass's camera is in the trace and compared
(`compare camera`, the game-files test's `camera` and, with the hits
given so that the ambusher dies and the last cinematic comes,
`damage-camera`). On each release every cinematic and shot the program
runs in STL12 starts and ends at its pass natively, three cinematics
and nine shots on each release (the last cinematic only with the hits
given, the ambusher killed at the program's pass); the director's eye
within 0.016, 0.017 and 0.023 of the program's through the opening and
the ambush's start, and 0.30, 0.58 and 0.95 in the last, whose offset
is turned by the player's ship's way, some 0.005 apart natively; its
aim within 0.02 but where the target is a craft the native flight puts
elsewhere (the opening's shuttle, 0.89 at most). The chase
camera, a stand-in, is nowhere within 0.5 of the program's; it and the
rest of 7's items go to **7b**. The first divergences without the
speech are kept (495, 451, 474), and with `-hosted-hits` every hit and
the death at the program's pass, the hulls within 0.001; the
`ai-damage` and `ai-flight` records are as they were.

Slice 6b is partial: the AI now chooses and fires its weapons as the
program's does, but the ambush isn't yet near enough the program's to
meet the gate. Its attack asks its craft to choose its weapons on a
time drawn from the program's generator (0x4a6a40), which fires its
beams and pulses, and the weapons system fires its pulses on each pass
while any reaches the target; a pulse cannon reaches by the AI's
reckoning and both crafts' radii, 1,100 and more where 400 was taken,
and shoots when its wait, drawn again each shot, is done
([systems/combat.md](systems/combat.md#firing)). The weapons' level is
weighed where the program weighs it (0x5d78f0), no longer inferred. The
hosted trace has the weapons' draws too, given natively by
`-hosted-draws`. With them the native AI's hits are 805, 1,577 and
1,740 against the program's 1,704, 1,984 and 2,395: the cloverleaves
hit about as often as the program's, the flyby twice as often, and the
Enterprise's beam, Reluva's, for too much, so the ambusher dies at
5,157, 6,084 and 6,974 against 7,253, 7,233 and 8,132; hardly a hit at
the program's pass (2, 3, 0), the hulls' furthest 602, 351 and 489
apart ([systems/ai.md](systems/ai.md#stl12s-ambush)). With Reluva's own
draws the ambushers' pulses hit 697, 424 and 539 times and the
Enterprise, F finding nothing, none. The beams' timing, the torpedoes',
the pulses' aim and arcs, when 0x445240 lets the attack fire, and the
rest of 6b's items go to **6c**. The first divergences without the
speech are kept (495, 451, 474), and with `-hosted-hits` every hit and
the death at the program's pass, the hulls within 0.001.

Slice 6d is partial: each craft now flies within 0.5 of the program's
from the ambush's start to the Enterprise's attack on 1.0, but from
there the flight parts and the gate isn't met. The world's step goes in
the program's order, probed: every AI steers and chooses its weapons,
the oldest first, before any craft flies, so an attack aims at its
target's place as the pass began; then each craft flies, the newest
first, and its weapons system steps; the repairs and the weapons'
steps come after ([native-game.md](systems/native-game.md#the-game-cycle)).
The flyby steers straight for its goal, as the program's with its
pathfinder's flag clear, not for a point ahead; the engines' figures go
by their system's health; and a pulse's wait runs down by the weapon's
seconds, quickened by its craft's power to its weapons (0x634f30), so
with the draws given the ambushers' shots are made at the program's
passes ([systems/ai.md](systems/ai.md#stl12s-ambush),
[systems/combat.md](systems/combat.md#firing)). Each craft's flight is
now in the trace and compared (`compare flight`, the game-files test's
`ai-flight`). On 1.0 the flyby ambusher keeps within 0.5 to 4,152
(3,807 before), the cloverleaves to 4,161 and 4,164 and the Enterprise
to 4,152, where its speed falls and the program's doesn't: its curve's
bend near nothing, whose sign the program's floats decide (0x4beef0;
followed alone it left the crafts further, so it goes to 6e). On 1.1
and 1.2 the Enterprise is apart at warp before the ambush, so the
ambushers part from the program's sooner than on 1.0 (the flyby at
3,673 and 3,897, where it was 3,301 and 3,507). An attack's weapons
are chosen before its manoeuvre's flight draws, as the program's. With
the draws given the native hits are 1,594, 1,545 and 1,862 against the
program's 1,704, 1,984 and 2,395, 38, 16 and 29 at its pass; the
ambusher dies at 6,431, 5,964 and 6,606 against 7,253, 7,233 and
8,132; the hulls' furthest 312, 363 and 419 apart. With Reluva's own
draws, 709, 402 and 534 hits and F still finds nothing. The curve's
floats, the heading at warp, the pulses' meeting, the flyby's pause, the torpedoes and the rest of
6d's items go to **6e**. F finds nothing on Reluva's own draws as the
third ambusher draws a cloverleaf there, 276 from the program's flyby
ambusher, where the script points, by 4,150 on 1.0. The first
divergences without the speech are kept (495, 451, 474), and with
`-hosted-hits` every hit and the death at the program's pass, the
hulls within 0.001.

Slice 6c is partial: the weapons are now the program's but for the
torpedoes, and the Enterprise's beams match the program's where the
flight does, but the flight drifts and the gate isn't met. A craft's
weapons system keeps its energy, drained while its beams are held,
restored at the program's rate and spent by each pulse, and the AI's
beams and pulses need what the program's do; a beam is held, hitting
each pass for 0.4 of its damage by its seconds held and its target's
distance over its reach, until the energy is gone; the player's key
fires the phasers once a press, the next cycle; and a weapon reaches
only from its hardpoints, within their arcs, placed from the model
([systems/combat.md](systems/combat.md#firing)). With the draws given
the Enterprise's first beam is the program's on all three releases, to
the pass and the hit, and on 1.0 its first 13 beams are made at the
program's passes; the ambusher dies at 6,315, 5,460 and 6,277 against
7,253, 7,233 and 8,132 (5,157, 6,084 and 6,974 before), of 1,324,
1,343 and 1,576 native hits, 6, 8 and 1 at the program's pass, the
hulls' furthest 310, 515 and 510 apart
([systems/ai.md](systems/ai.md#stl12s-ambush)): some presses reach
natively where the program's craft is turned away, and the flyby fires
through passes where the program's pauses. With Reluva's own draws the
ambushers' pulses hit 600, 340 and 497 times and the Enterprise, F
finding nothing, none. The flight's drift, the torpedoes, the pulses'
aim, F on Reluva's own draws and the rest of 6c's items go to **6d**.
The first divergences without the speech are kept (495, 451, 474), and
with `-hosted-hits` every hit and the death at the program's pass, the
hulls within 0.001.

Slice 6 is partial: the ambush is fought by the native AI, but not
near enough the program's to meet its gate. The mission's `+0x26c`
orders each ambusher to attack, the attack draws its manoeuvre from the
program's chances (two cloverleaves and a flyby in STL12), and the
flyby's and the cloverleaf's geometry are the program's, checked
against its AI's fields probed through the ambush
([systems/ai.md](systems/ai.md)). The AI's draws differ from the
program's at once (it draws for things Reluva doesn't), so the hosted
trace now has them (`draw` lines) and `-hosted-draws` gives each the
program's state, as `-hosted-hits` does the hits; with them the
ambushers' manoeuvres are the program's, the cloverleaves keep the
program's loops, F's pick (taken anew with the pass's pointer moves)
finds the flyby ambusher, the player's craft flies by it and its beam
lands: 500, 407 and 420 native hits against the program's 1,704, 1,984
and 2,395, the ambusher dead at 7,113, 5,721 and 6,196 against 7,253,
7,233 and 8,132 ([systems/ai.md](systems/ai.md#stl12s-ambush)). The
cloverleaves hardly hit, as Reluva's pulses reach their range, 400,
where the program's AI fires from its loops 260 to 540 out; with
Reluva's own draws the third ambusher draws a cloverleaf, F finds no
ambusher and nothing is hit. How the program's AI fires (0x445240),
the circle and the chase, its other modes and the rest of slice 6's
items go to **6b**. What was pulled forward: the hits' weighing by the
weapons' level (5's weapons), which the ambushers' traced pulses and
torpedoes show. The first divergences without the speech are kept
(495, 451, 474), and with `-hosted-hits` every hit and the death at
the program's pass; with `-hosted-speech` the native game now runs past
the ambush's scripted orders to the cinematic's end, `+0x620` (9's).

Slice 5 met its target with the program's hits given: with
`-hosted-speech -hosted-hits` the native game takes every hit the
program's weapons dealt in STL12's ambush at its pass, on the same
craft by the same attacker (1,704, 1,984 and 2,395 on 1.0, 1.1 and
1.2), kills the ambusher at the program's pass (7,253, 7,233 and
8,132), and keeps every craft's hull and shields within 0.001 of the
program's at the passes compared ([systems/combat.md](systems/combat.md#stl12s-ambush)).
Each hit's draws are the program's generator's from the state the
trace gives, as the AI and the effects draw from it too. With its own
weapons it deals none: nothing flies the crafts after the ambush's
cinematic, so the Enterprise isn't where the program's is and F picks
nothing. That, and the weapons in flight (how often a beam hits, a
torpedo's flight and aim, the hit chances, the AI's choices), go to
**6** (6b's now); what `+0x43c` is (a craft spared its hull's damage and left out
of the strengths) to 6 with the direct control; `+0x3dc`'s flag and
`+0x618`'s byte, read by the crafts and answered as the program's
start has them, to 9. The first divergences without the speech are
kept (495, 451, 474); with it the native game now runs past the ambush
to `+0x288`, a scripted craft's order, at 3,781, 3,279 and 3,483. What
was pulled forward, and why: the camera shot's legs and the script it
holds (7's), as the ambush's script turns damage on the pass after its
shot; `+0x5fc`, planned for 9 as a tracker, which it isn't, and
`+0x3dc` (9's), as the ambush calls them; what `+0x524`'s flag does to a shot
stays 7's (`yayapath`).

Slice 4e met slice 4's gate: with `-hosted-speech`, the native game
spawns STL12's three ambushers at the program's passes on every
release, with its ids, definitions and states, within 0.021 of its
places (`compare spawns`: three at the same pass), and runs to the
ambush's first call the native mission makes otherwise (`+0x3dc`, a
global flag, slice 9's, at 3,781, 3,279 and 3,483). What 4d left
was the native ship's way round the planet: the orbit's angle was the
program's data's eighth of a turn where `RTS_CFG.h` gives a sixth
(read at its start), and the control, the arrival, a new order's
first pass, the warp key's point and the hold near the planet were
each a little off ([native-game.md](systems/native-game.md#flight)).
With them the ship is within 0.09 of the program's through the orbit
and the scan on every release, and within 0.5 at every pass through
the warp on 1.0 (0.25 at most); not on 1.1 and 1.2, where its heading
is 6e-5 of a radian off from a turn before the warp (2,790 to 2,820 on
1.1), which the warp's 2,113.65 a second makes 0.5 from 3,219 and 1.18
by 3,278 on 1.1, 0.5 from 3,445 and 0.69 by 3,482 on 1.2. Where that
heading comes apart, at the fifth figure, and why the program's speed
at warp falls by a 0.0007 (1.0) go to **6** with the AI's flight; the
places compared with `kTraceTolerance` are each 50th pass, so the
trace step's record holds the ambushers, not the ship's every pass.
`planet_nothing`'s turning scale stays open (6): a comparison gives
the program's turning, so it doesn't move the ship. What was pulled
forward, and why: `RTS_CFG.h`'s four figures (6's AI rules), and
config.cfg's numbers as LConfig makes them (the engines' 0.3333 is the
warp's speed), as the ship's way needs them.

Slice 4d moved on, and slice 4's gate, **still not met** though near:
the native game, given the hosted run's input where the program took
it and its planets' turning, follows the program through the
objectives' screen, F's orbit of the planet, the scan and Q's warp to
the iceteroid on every release, and spawns the three ambushers with the
program's ids, definitions and places (within 0.03), but late: at pass
3,797 for 3,781 on 1.0, 3,286 for 3,279 on 1.1 and 3,499 for 3,483 on
1.2 (`compare spawns`: three hosted, three native, none at the same
pass). What blocks it: the native ship, within 5 of the program's up to
the orbit, goes round the planet wider and lower than the program's
(the way it is given is the program's; the control's turning to a way,
the native one of the player's keys, differs, as yet not found where),
200 off by 3,649 on 1.0, so it leaves the planet's warp suppression
later. That goes to **6** with the AI's other orders, as the control's
mode 0 is the AI's. Moved on with it: how the type 2 order flies (the
ship is still when it's given, so it stays); what the default command
gives an object that isn't a planet (the iceteroid's F, which the run
follows with Q); what scale makes a planet's turning from its
definition's (`planet_nothing`: 0.04925 for 0.015); and which of the
opening's last calls starts the flight interface (`+0x52c` is taken for
it): all to 6, the last to 9 with the interface's modes. What was
pulled forward, and why: the orbit (6's AI) and the warp key's point
(9's interface), as the spawn needs them; the flight interface's choice
of the player's ship (9's modes), as it stops the ship the program
stops; and where the program takes each input, which 4c sent to 9, so
the scan is seen at the program's pass on 1.1 and 1.2 too. The
interface's step now comes before the missions' pass in the native
cycle, as the program's does.

Slice 4c moved on, and slice 4's gate, **still not met**: the native
game takes the hosted run's own inputs at their passes and follows the
program through the HUD's calls, its objectives' screen, F's order to
the planet and the scan, but spawns no ambusher on any release
(`compare spawns`: three hosted, none native). What blocks it, with
where each goes:

- after its order of type 0x1c the program's ship goes on round the
  planet (as if orbiting; 0x43e660 and the AI's process past 0x446af9
  aren't traced), where the native ship stops at its goal; from its
  other place the menu turns the camera 7.5° otherwise, so the run's
  pointer moves leave the crosshair off the iceteroid and F orders
  nothing: to **6**, the AI's handling of the commands' orders (0x1c,
  0x22) with its other orders;
- the native warp from there starts about 150 passes after the
  program's (3,995 for 3,781 with the iceteroid given by hand), held by
  the planet's suppression: to 6 with the same orders;
- on 1.1 and 1.2 the native scan comes a pass late: a hosted run's input
  is placed by the pass it came after, not by when the program read it
  (its message taken, or its device's state read): to **9**, with the
  interface's events, recording where the program takes each input.

What was pulled forward, and why: the HUD's calls STL12 makes before
its ambush, answered as state, not drawn (slice 9's: `+0x328`'s count,
`+0x458`'s screen, `+0x5f4` and `+0x5f8` by ui/scriptinterface.xml);
the crosshair, the camera's turn, F's timer, the context menu's layout
and Scan (9's interface), and the orders of type 0x1c and 0x22 (6's
AI), as the spawn's comparison needs them; the objectives' Close by its
place in ui/objectives.xml (10's screens), as the run's first click.
The shell's steps before the mission's first pass stay 10's: the
replay skips them, their effect the missions see being the Tutorial
(`-tutorial off`). Left as they were: the window's keys and its camera
(slice 3c's design; the window doesn't give the pointer to the game);
the default command's point beside a friendly craft (`besideTarget`,
read but not given), the menu's other commands, `moveInDirection` and
the sensors' range, to 9; the camera's eye and its motion (pivotRadius,
smoothing), to 7.

Slice 4b moved on, and slice 4's gate: STL12's ambushers are now in
the hosted trace on every release, but not the native game's, so the
spawns aren't compared yet (`compare spawns`: three hosted, none
native). Two things block it, each a later slice's, and neither was
pulled forward: the native mission's divergence at the HUD's message
(`+0x484`) and the HUD's calls after it, to 9; and the player's
commands, which need the program's camera turned by the pointer
(0x52cc70), its highlighting by the camera's matrix, the context menu's
layout, the default order to a point near a planet (0x4cf120 into the
group's +0x1d8 and the AI) and Q's warp to that order's point, to 9 with
the HUD's modes, and 6 for the order in the AI. With those, the same
run's inputs would drive the native game: the hosted script's steps by
the passes they land in. The flight's keys' effect through
`setDirectControl` (0x4ce1d0) isn't traced, so the window's keys stay
Reluva's own, to 9 as before. What was pulled forward, and why: the
scan's record and its three slots (slice 9's interface, as the ambush
waits on it and the record is the world's, not the HUD's), and the
options' Tutorial as a switch of `play` (slice 10's options, as the
trace's run turns it off).

Slice 4 moved on: STL12's ambushers compared with the program's,
which its hosted run doesn't reach by script: as the mission starts
the program stops its passes under a screen ([0x765c9c], 0x524ac0)
that neither a key nor a click tried takes away, and past it the
player must scan a planet and fly 26,000 units by the HUD and the
keys; so to 9, where the program's keys go through the interface's
events and a hosted run can be played on by the same script as the
native game (the spawn's comparison, `compare spawns`, is in the
`trace` step's record for then). The group a spawned craft's class
gives it and what [0x762e10] and its +0xe0 do with it, and the order
of type 4 and the group `+0x388` gives, to 6 with the AI's orders;
where the teams' values start and what reads them (STL12 calls none of
the readers), to 5 and 6 with the weapons and the AI that do; the
spawned objects drawn, to 7 with the scene's camera; `+0x484`, the
next divergence with the speech's answers replayed, to 9 with the
HUD's messages.

Slice 3c moved on: going round craft, starbases and moving planets
(0x48b5b0, 0x438296, 0x487ac0), a path's end (0x441897), and the orders
a stopped warp gives (0x4a7d32 to 0x4a7f01) to 6 with the AI's orders,
as STL12's opening reaches none of them before the trace's last
compared pass; the asteroids' drift and the idle craft's nudges, which
the world's part (0x4749a0, 0x5a4e00) gives and which weren't traced,
to 6 as well, beside the idle AI; what the flight's keys do in the
program, through the interface's events (`PitchControlAlive`, the
throttle's widget, `WarpKey`), to 9 with the HUD that sends them, so the
keys stay Reluva's own until then; and why STL12's shuttle starts
slower than Reluva's after its warp (3.6 units off from pass 460), with
the next slice that compares past it.

Slice 3b moved on, to 3c: the warp, which STL12's shuttle starts at
pass 366 on 1.0 (the trace's next objects, at pass 400, have it 55 to
2,600 units off by release), a part of the control and the AI of its
own (stages, timers, the inhibit) that the calls compared don't reach
before each release's first speech; the
craft's radius, whose source in the program wasn't found (it keeps the
shuttle 0.5 to 1.25 units off at passes 50 to 250, where the program's
radius by hand keeps it within 0.008); going round what isn't a still
planet, and a path's end, which STL12's opening doesn't reach; the
drift, not traced; and the player's keys, whose reading of `input.map`
and whose branch of the control are each a trace of their own, with
nothing in STL12's opening to compare against before the shuttle's
flight was right.

Slice 3 moved on: the program's own flight, the player's keys and the
asteroids' drift to a slice of their own (3b), before the AI's, which
flies the same way; `+0x2bc` and the path slots `+0x678` and `+0x680`,
which STL12's opening doesn't reach, to 6 with the orders; what reads
the teams' values `+0x44c` sets to 4; music and speech, answered here
as none playing, stay 8's, whose `+0x4a8` is now STL12's first
divergence on 1.0 and 1.2.

Slice 2 moved on: the camera path's answers (`+0x4f4`, `+0x524`) to
slice 3, as STL12's opening needs them with its shuttle's flight;
`+0x0cc`, `+0x38c`, `+0x388` and `+0x3cc` (the teams) to 4; the
hull's ratios to 5; the scripted crafts' orders and flags to 6;
`+0x218`, `+0x3dc` and the global setters `+0x3c0`, `+0x3c4`, `+0x5fc`
and `+0x620` to 9 and 10 with the interface they set.

### Risks

- **Speed under the interpreter (B).** Nothing as recent as 2006 has been
  hosted. The JIT runs small x87 loops at about a billion instructions a
  second ([jit.md](../../common/x86/jit.md)), but a game gains less than
  its loops do. The program starts five threads (movies, input, the
  campaign list, a scheduler and streamed sound), and the emulator's
  threads take turns on one processor.
- **Direct3D 9 and D3DX effects (B).** The device, its resources and
  states are wide, though much follows Direct3D 8's stand-in. Effects
  arrive as HLSL source. Reluva won't compile HLSL: the stand-in reads
  each effect's declarations and passes, and maps each shader to one of
  Reluva's own, checked against the source's hash.
- **The size of a native engine (A).** It is the whole game: the
  interface alone is about half a megabyte of code, and the simulation
  (the order things update in within the world's part of the cycle,
  ships' systems, weapons, the AI, the cameras) isn't traced yet; the
  cycle itself and the missions' pass are
  ([native-game.md](systems/native-game.md#the-game-cycle)). Single player seems to
  run on the same orders and rounds as network play *(inferred)*. The
  program keeps a sync ring in every game *(inferred)*, and writes it
  only when a network game goes out of sync; recorded replays have no
  way in from the interface *(from the code)*. The hosted program's ring
  can be read from its memory to check a native engine
  ([program.md](research/program.md#the-sync-log)).
- **The effects' look.** They are rewritten by hand, so screenshots of
  the original on a Direct3D 9 card are needed to compare them, each
  effect at each Graphics Detail
  ([to-record.md](research/to-record.md#2-the-effects)).
- **Determinism for network play (A).** Lockstep needs the original's x87
  arithmetic and its sync random generator exactly. B gets both by
  construction.
- **The original has to be seen running**: a Windows machine with a
  Direct3D 9 card, or recordings. Without them, timings, camera feel and
  the effects stay in [UNCONFIRMED.md](UNCONFIRMED.md). The saves, too,
  need files made by the original. What to record is
  [listed](research/to-record.md).

### Open questions

- **Bethesda's Legacy Mission Editor** (2007) holds the C++ headers the
  missions were built against, among them the `ScriptInterface` class,
  and the missions' own sources. Its licence allows only personal,
  non-commercial use with the game, and keeps it Bethesda's, so it is
  left unread, as Raven's Elite Force source is
  ([Decisions](#decisions)). Whether its headers could ever be read as
  published documentation of the interface, as Microsoft's SDK headers
  are for DirectX, is for the project's owner to decide
  ([public-sources.md](research/public-sources.md#the-mission-editor)).
- **The tutorial**: `ui/tutorial.xml` and a tutorial mode in the program
  exist, but what drives them isn't traced.
- **The German edition and the Direct2Drive download** aren't at hand.
  Their signatures, and whether the patches fit them, are unknown.
- **What 1.1 and 1.2 change in the program** is known by function, not
  yet by behaviour, beyond their notes and the damaged parts
  ([program.md](research/program.md#what-the-patches-change)).

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for this one game, `stlegacy` | Mad3D and the program are Mad Doc's own. Armada II ran on Activision's Storm3D, and Empire Earth II's Mad3D is another program *(published)*. If a game turns out to share this one's program, the engine moves to the family layout ([DOCUMENTATION_STANDARD.md](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)) |
| December 2026 | Detection and cheap probes first, then a hosted spike with a gate between hosting the program (B) and a native engine (A); the readers, the DVD's import and the renderer after it | As Need for Speed III and Jedi Knight: hosting plays as the original by construction ([Two ways to play it](#two-ways-to-play-it)). The probes and the gate settle the way before weeks of shared work, and import from an installed folder works today |
| December 2026 | The missions are never rewritten: their DLLs run in the x86 interpreter in either way | 773 rules, 825 actions and 18,484 calls into the game, from about 750 KB of code. Rewriting them would put the game's mission logic in the repository, and user-made missions would stop working |
| December 2026 | Reluva stands in for the Microsoft DLLs installed beside the game (`d3dx9_27.dll`, `msvcp71.dll`, `msvcr71.dll`) and for `binkw32.dll`; none of them runs | As LEGO Island's plan decided: Reluva stands in for DirectX itself, from Microsoft's published documentation. Bink is decoded by Reluva's own code |
| December 2026 | The game's HLSL effect sources are read for what each effect computes, as the game's own files; Reluva's shaders are written anew | [CONTRIBUTING.md](../../../CONTRIBUTING.md) allows the game's own data files; the effects' code stays in the player's copy |
| December 2026 | The stau project's write-up and code of Armada's SOD models (MIT licence) may be read as a guide to the format's family; every fact is checked against Legacy's own M3D files and no code is taken | A published description of an ancestor format, as the community's write-ups are for LEGO Island |
| December 2026 | Bethesda's Legacy Mission Editor isn't read: neither its headers nor its missions' sources. Before this was decided, its file listing, its licence, one project file and a count of the keywords in two of its sources were looked at; nothing from inside it is used | Its licence allows only personal, non-commercial use with the game. Elite Force's plan treats Raven's published game source, whose licence also restricts it, like the leaked source [CONTRIBUTING.md](../../../CONTRIBUTING.md) warns about ([PLAN.md](../idtech3/PLAN.md#game-code-open-questions)). The mission DLLs run as they are, so the interface is worked out from the program and the DLLs |
| December 2026 | Addresses in these pages are 1.0's, the DVD's, unless a release is named. Reluva plays as the release it is given, with that release's data; where one must be chosen (a native engine's defaults, the tests), it is 1.2, and each way 1.0 differs is listed. A network game is between players of one release | The three programs are one source tree built three times, with the same mission interface; about 90 of some 17,600 functions differ ([program.md](research/program.md#what-the-patches-change)). 1.2 is the last, and fixed network play's losses of sync, the cameras and the mouse's lag *(published)*. But 1.1 also stopped damaged parts being hidden, which modders report as nacelles no longer breaking off *(published)*, so taking 1.2 alone would drop something players of 1.0 see |
| December 2026 | The official patches 1.1 and 1.2 are recognised and imported from the player's own copies; none is in the repository | No game file is committed ([COMMIT_STANDARD.md](../../COMMIT_STANDARD.md#what-a-commit-holds)) |
| December 2026 | A folder holding `Legacy.exe`, `NetworkManager.dll` and `db.pak` that matches no known release is added and imported as an unknown release, and said to be one; never refused | [ADDING_AN_ENGINE.md](../../ADDING_AN_ENGINE.md#2-recognise-the-game): releases not in the table are allowed but not supported. The German edition and Direct2Drive's download haven't been seen |
| December 2026 | An import leaves out the install's `DirectX/` | It is Microsoft's DirectX setup, which the game's setup runs; Reluva stands in for DirectX, and the game doesn't read the folder *(inferred)* |
| December 2026 | The DVD (a drive, a folder of its files or its image) is recognised by its setup's file names and imported from its setup's database and cabinets. Where they can't be read, it gives a plan of no files that says why and waits for the installed folder (*Add Installed Game...*) | *Add Game...* on it would otherwise say no game was found there. Nothing on the DVD runs, so no setup is needed; a DVD whose setup Reluva can't read (damaged, or an edition not seen) can still be installed on Windows and added |
| December 2026 | The DVD's import lays the files out as the setup's database says, under `INSTALLDIR`, and does nothing else the setup does: no registry value, no shortcuts, no DirectX | The install is that folder's files and nothing more ([game-files.md](systems/game-files.md#the-install)); what the setup writes elsewhere is Windows' ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)) |
| December 2026 | A DVD whose database isn't English 1.0's (by its `ProductCode`) is imported all the same, as an unknown release, and said to be one | As an installed folder that matches no release: allowed, not supported |
| December 2026 | The official patches are applied as an import runs, over the plan's files, by their own databases' tables, and do nothing else their setups do; a patch is known by its database's ProductCode, each file checked against its size and `MsiFileHash` | A patch is its database's files laid over the game's folder ([game-files.md](systems/game-files.md#the-patches)); its setup's records, an update check and an Add or Remove Programs entry are Windows' ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)). The ProductCode tells the patch whatever its file's name; the hashes catch a damaged download |
| December 2026 | *Verify Game Files* checks every file of a release by a table built in of 32 bits of each path's MD5 and of each file's, not names; missing files are counted by folder, damaged ones named | The table is 262 KB; with names it would be the game's list of 14,489 files, 712 KB of it more. A file the table can't name is found again by the player's own copy: the folder says where, and a fresh import mends it |
| December 2026 | Started before it can be played, the game ends at once with the reason, rather than showing an empty screen | The player is told at once, rather than facing a black window; no play time is counted; it can be tested without a window |
| December 2026 | What only the original running can show is asked for in [a list](research/to-record.md), and none of what comes back is committed | The game's pictures, sound and saves are its own ([CONTRIBUTING.md](../../../CONTRIBUTING.md)); what they show is written into these pages |
| December 2026 | Phase 3's probes are `reluva-tool stlegacy start` and `reluva-tool stlegacy mission`; `run` is kept for phase 4's hosted program | A probe stops at the first call nothing stands in for, or answers the missions with a made-up game; `run` is to play, and to say how far and how fast |
| December 2026 | The start probe's `-own` loads the game's own copy of a DLL in Reluva's place, to see what comes after the first call nothing stands in for; the hosted game never does | The decision to stand in for the Microsoft DLLs holds for play; the probe's runs on the game's C runtimes sized phase 4 past MSVCP71 ([running.md](systems/running.md#past-msvcp71-on-the-games-own-runtimes)) |
| December 2026 | The gate chose A: a native engine, the missions' DLLs hosted through a native `ScriptInterface`; the hosted program is kept as a probe and reference, not as the way to play | The busiest skirmish (four fleets, the most a skirmish map takes) ran at 26 to 36 frames a second on the mean, under 30 in 40 of 70 ten-second windows, with nothing drawn, and 74 to 88% of the time was the program's own code ([The gate](#the-gate)). The menu and `STL12`'s opening met their lines |
| December 2026 | Phase 8 is planned in slices to STL12, each a vertical one tested by the game-files test's `native` step, and its first is the skeleton ([Phase 8 in slices](#phase-8-in-slices)) | The mission says what's needed next: what it waits on is counted by slot |
| December 2026 | The native game's cycle is a fixed 20 ms, the menus' fixed step, where the single player's is the frame's time | A run goes the same way each time, so the tests can say what it does; the difference is listed in [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) |
| December 2026 | The hosted program and the native game write one trace format of the interface, and the native game is compared with the hosted one pass by pass, each pass as long as the hosted one's | The two clocks differ (the frame's time by the instruction clock, and 20 ms): aligning by pass compares the answers, and the timers fall at the same pass |
| December 2026 | The native game's missions' machinery (variables, timers, rules, scripts) is native, in `game/mission_host.h`, not the probe's `FakeGame`, which stays as phase 3 made it | The probe answers with a made-up game to find out what the missions ask; the native host answers as the program does, and its pass is the game's |
| December 2026 | The GPU's scene code (`render/model_gpu.h`, `render/map_gpu.h`, `render/textures.h`) moves from the viewer's pages into the engine | The engine draws the game with it; the viewer keeps using it |
| December 2026 | Phase 7 starts with a survey of every effect's passes, and builds the renderer's shared parts in the order the survey shows them needed ([renderer3d-plan.md](../../renderer3d-plan.md#decisions)): texture stages and render targets first, then the texture forms, tangents and programs; the effects are written in GLSL as Reluva's own programs | The survey sizes each part before it's written (at most four textures a pass, render targets at every level, `ps_2_0` already at Low); GLSL keeps the rewritten effects apart from the shipped HLSL's text |

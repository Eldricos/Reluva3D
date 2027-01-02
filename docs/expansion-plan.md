# DOS games, XP-era games and the picture: plan

## Goal

Reluva runs the programs of Windows 3.1 to early XP games today, and some
DOS and later games through engines of its own. This plan takes it in
three directions at once:

- **DOS games**, from the real-mode games of the late 1980s to the 32-bit
  DOS-extender games of 1993 to 1997, run by their own programs.
- **Windows games up to about 2005**: SSE processors, Direct3D 8 and 9,
  DirectSound 8, the installers and films of the time.
- **The picture, for every game**: more scaling choices, CRT and other
  vintage filters, a choice of graphics API and 3D card per game (Glide's
  "Voodoo look" among them), higher rendering resolution that keeps the
  HUD sharp, and anti-aliasing.

"Done" is, for each track in [Phases](#phases), its last phase committed
with its tests and its page in `docs/common/`, and for DOS and XP-era
games, at least one game of each kind playing from the launcher through
the [launcher integration checklist](launcher-integration.md#checklist).

It carries on from the [Windows 95 and 98 plan](graphics-audio-plan.md),
which stopped at DirectX 7 and left DOS out, and the
[Windows 3.1 plan](win31-media.md).

### What there is

Read from the source in December 2026.

| Area | There now | Missing |
|---|---|---|
| DOS | No DOS emulator: [Harbinger](engines/stharbinger/README.md) is a reimplementation. Pieces to reuse: two LE readers in `src/engines/stharbinger/`, the 16-bit processor (`src/emulation/x86/cpu16.cpp`, protected mode only), interrupt 21h's file functions for Win16 (`src/emulation/x86/win16_files.cpp`), Nuked OPL3 (behind the FM MIDI synthesizer only, `src/audio/fm_synth.cpp`), the General MIDI synthesizer, VOC, CUE and ISO 9660 readers, CD audio | Real mode, DPMI, BIOS, PC devices (PIC, PIT, keyboard controller, DMA), VGA and VESA, Sound Blaster, MPU-401, MSCDEX |
| The processor ([cpu.md](common/x86/cpu.md)) | 32-bit integer instructions with CMOV and CMPXCHG8B, the x87 with FCOMI and FCMOV, MMX, SSE, SSE2 and SSE3 (but MONITOR and MWAIT), 3DNow! with its extensions, and FXSAVE; a JIT on x86-64 Windows and Linux; about 135 million instructions a second interpreted in NFS III, 200 to 500 million with the JIT in Jedi Knight's start-up; [CPU profiles](common/x86/cpu-profiles.md) from the Pentium to the Pentium 4 and the AMD-K6 to the Athlon XP, chosen with `cpu` and `cpu_mhz`, which the launcher offers in four of the hosting engines ([used by](common/x86/cpu-profiles.md#used-by)). Without one, CPUID reports the Pentium MMX's family and model, without MMX unless an engine asks (NFS III's host can) | The leaves of the Pentium II's later models, the earlier Athlons, the Duron and the Athlon 64 |
| Windows ([windows.md](common/x86/windows.md)) | Most of KERNEL32, USER32 and GDI32, the registry, COM, exceptions, the Visual C++ 6, 7 and 8 C runtimes and 6's and 7.1's C++ libraries, Winsock; XP-era calls opt-in (`src/emulation/x86/win32_xp.cpp`); the version XP RTM by default (NFS III and Yahtzee answer 98 and 95 with stand-ins of their own), and [Windows versions](common/x86/windows.md#windows-versions) from 95 to XP SP2 chosen with `windows_version`, in the same four engines, each with its loader's static TLS, and NT's with TLS callbacks and NT's thread block; VERSION.dll's functions for any program that imports them (NFS III has its own) | A generic host: each of the seven hosting engines writes its own process and player. `DLL_PROCESS_DETACH`, VERSION.dll loaded by name, MSVCP80 |
| Direct3D ([directx.md](common/x86/directx.md)) | 1 to 7, and 8 with vertex and pixel shaders 1.x interpreted on the processor, drawn by a software rasterizer or compute kernels, at the game's own resolution | Direct3D 8 offered to any game (`MediaLibraries::Machine::directX8` has it, with DirectInput 8 and DirectSound 8, but no host turns it on yet), Direct3D 9, multisampling |
| Glide ([glide.md](common/graphics/glide.md)) | Glide 2.1, 2 and 3 on five boards, with the Voodoo's 16-bit pixels, dither and filtering, in software and on the GPU, and the Voodoo2 and 3's video filter; the player's board, filter, dither and gamma in the launcher | Higher resolution, FSAA; only NFS offers it |
| Presentation | SDL's renderer on SDL_GPU (Vulkan or Metal): letterboxed, stretched, filled or whole multiples; sharp, nearest or smooth, 3D frames too; window 1x to 8x | Any post-processing stage; aspect correction; overscan crop. A Windows PC without Vulkan has no GPU device at all, so no 3D (`src/backends/platform/sdl3/sdl_system.cpp`) |
| Higher resolution and anti-aliasing | Only in engines that do it themselves: render scale in Sith and NFS (their 2D enlarged by the renderer, on the GPU), multisampling in Sith and AWE; Jedi Knight's Direct3D scenes replayed on the GPU at 1x to 4x (`src/engines/sith/render/scene_gpu.h`) | Anything shared: every hosted Direct3D, OpenGL and Glide game draws at its own resolution |
| Choosing the graphics API | NFS's own `renderer` choice; nothing shared | A per-game choice for hosted games, card profiles |
| Sound | DirectSound 1 to 7 with 3D, EAX 2, A3D, WINMM, MIDI, ACM's PCM and ADPCM; DirectSound 8 opt-in, refusing effects | OpenAL, EAX 3 and 4, DirectSound 8's effects, ACM's MP3; music, effects and speech volumes for every game; a player's choice of MIDI synthesizer for every game (SimAnt alone has one: `midi_instruments`, a SoundFont or DLS file) |
| Films and installers | Bink, Smacker, Cinepak, Indeo 5, AVI, QuickTime; ZIP, InstallShield's .Z archives and 7 cabinets (`src/common/installshield.cpp`), Wise, Setup Factory, COMPRESS.EXE's SZDD and KWAJ (with MSZIP), ISO 9660 and CUE sheets | MPEG-1 and 2, WMV, Indeo 3 and 4; Microsoft cabinets, InstallShield 5, 6 and 8 to 12, Windows Installer, other disc images |

### What can't be promised

- **Speed limits the XP years more than any library does.** Minimum specs
  of 2003 to 2005 (a 1 to 1.5 GHz Pentium III, Athlon or Pentium 4) run
  roughly 0.7 to 1.5 billion instructions a second. With the JIT work in
  [E](#e-xp-era-games-the-processor-and-windows), 0.8 to 1.5 billion is
  plausible on a fast desktop *(inferred)*: enough for games whose minimum
  is around a 1 GHz Pentium III, if their heavy work is in stand-ins that
  run at the host's speed (Direct3D, mixing, codecs). CPU-heavy games of
  2004 and 2005 would need a new JIT (register allocation, flags left out
  where unread), which isn't planned. macOS and ARM run the interpreter
  until an AArch64 JIT exists.
- **The true Voodoo look comes only from a game's own Glide renderer.**
  For any other renderer it's an approximation, as
  [C](#c-choosing-the-graphics-api-and-the-voodoo-look) says.
- **A DOS game draws into video memory itself**, so higher rendering
  resolution and anti-aliasing can't apply to it. It gets scaling, aspect
  correction and filters.
- **What a game reads back stays at its own resolution**: render-to-texture
  effects, back-buffer copies, the processor's own drawing. Higher
  resolution degrades there, but never breaks the game.
- **Copy protection** (SafeDisc 2 and 3, SecuROM, StarForce, DOS key
  disks) isn't run. A game's record names a build without it.

## Phases

Each item is a pull request or more of its own, one topic each
([COMMIT_STANDARD.md](COMMIT_STANDARD.md#pull-requests)), ending as the
Windows 95 plan's do: tests that call the interface as a program would,
its page in `docs/common/` with sources and confidence, the checks of
[AGENTS.md](../AGENTS.md#before-you-finish) passing, and the games already
supported looking and sounding as before, their records unchanged or each
change explained. New behaviour starts off (or as today, under a "legacy"
profile), so no recorded run moves until a game opts in.

Effort is a guess: **S** a few days, **M** one to two weeks, **L** a month
or more, **XL** several months. "Needs" names the items that come first.
Every item's effort was checked against the code; most first estimates
were low, and the figures here are the corrected ones.

### Quick wins

Small, independent and visible. Each is one pull request, and none needs
another. E1, E6, E7, E9, A1, A2, F1, F3, F4, F5, C1, C2, C3, B2, B3, G1 and D8 are done, and E2
to the AMD-K6; what is left of each is under its section.

| Item | What it gives | Effort |
|---|---|---|
| [E1](#e-xp-era-games-the-processor-and-windows) CMPXCHG8B | Fixes a live bug: CPUID reports it, and running it ends the run | S |
| [A1](#a-the-picture-scaling-and-crt-filters) Pixels and Fit | "Sharp" reaching 3D frames, a Nearest choice, stretch and fill, window sizes to 8x | S |
| [F1](#f-xp-era-games-graphics-sound-films-and-installers) An XP-era PC | Direct3D 8, DirectInput 8 and DirectSound 8 offered through `MediaLibraries::Machine`, and `reluva-tool media-needs` checking with them (it reports Direct3D 8 games as missing `Direct3DCreate8` today) | S |
| [C1](#c-choosing-the-graphics-api-and-the-voodoo-look) Voodoo video filter | The Voodoo2 and 3's output smoothing of the dither, asked for by `GR_VIDEO_SMOOTHING` | S |
| [C2](#c-choosing-the-graphics-api-and-the-voodoo-look), [C3](#c-choosing-the-graphics-api-and-the-voodoo-look) Glide for players | The board (with SLI), forced filtering, dither and gamma in the launcher, LOD bias in `reluva.ini`; one Glide set-up for every host, on the GPU | S each |
| [B2](#b-higher-resolution-and-anti-aliasing) Any-size overlay | The HUD drawn at its own size over a larger 3D picture, so Sith and NFS stop enlarging it on the processor | S |
| [B3](#b-higher-resolution-and-anti-aliasing) More display modes | Widescreen and higher modes offered to hosted games: the cheapest higher resolution of all, for games that already support it, with their own HUD layout | S |
| [E2](#e-xp-era-games-the-processor-and-windows), [E6](#e-xp-era-games-the-processor-and-windows), [E7](#e-xp-era-games-the-processor-and-windows), [E9](#e-xp-era-games-the-processor-and-windows) Machine identity | CPU profiles, a Windows version profile, VERSION.dll, static TLS | S each |
| [A2](#a-the-picture-scaling-and-crt-filters) Shader builds | One build over a list of shaders, with the tools' versions pinned and a CI check that the committed headers match | S |
| [G1](#g-shared-services-and-other-ideas) Launcher rows | Sliders, an Advanced section, rows that say why they're off | S |
| [F3](#f-xp-era-games-graphics-sound-films-and-installers), [F4](#f-xp-era-games-graphics-sound-films-and-installers), [F5](#f-xp-era-games-graphics-sound-films-and-installers) Sound and skinning | DirectSound 8's missing answers, ACM's MP3, Direct3D's vertex blending | S each |
| [D8](#d-dos-games) The OPL chip | Done: Nuked OPL3 as a chip with its timers, tested on its own ([the OPL chip](common/audio/opl.md)); on the PC's port bus with D4, reached by a game once D7's machine is in | S |

### A. The picture: scaling and CRT filters

One presentation stage draws every game's picture: 2D frames, 3D frames
and the frames of hosted games (which reach `updateScreen` as pictures
already). The HUD is part of the picture it filters; the launcher isn't.
It replaces SDL's logical presentation for games with a layout of its own
(the draw rectangle, the window size, mouse and cursor mapping, all from
one calculation), and draws through custom fragment shaders on SDL's
renderer (`SDL_GPURenderState`, in the SDL 3.4 the build pins). A
renderer without a GPU device (SDL picks Direct3D 11 on a Windows PC with
no Vulkan) gets a basic tier from SDL's blend modes; a choice the tier
can't do falls back and says so.

| Item | What | Effort | Needs |
|---|---|---|---|
| A1 | "Pixels" (sharp, nearest, smooth) for 3D frames and the overlay too; Fit (letterbox, stretch, fill); window size to 8x in the launcher; the old `smooth` key moved to `pixels` once, at every level, by library maintenance. Done | S | |
| A2 | Shader builds from a list, the tools' versions pinned and recorded in the headers, a CI check that the headers match their sources; one shared helper for making GPU shaders. Done: `tools/shaders.py` builds the three headers (the 3D renderer's and the Glide and Direct3D compute rasterizers') with glslang 15.1.0 and spirv-cross 2021.01.15, to the bytes the three `build.sh` scripts gave; CI's style job checks each header's recorded sources and builds it again; `sdl_shader.h` picks SPIR-V or Metal for the renderer and the kernels ([DEVELOPMENT.md](DEVELOPMENT.md#3d-rendering-and-shaders)) | S | |
| A3 | The presentation stage, in two PRs: (a) the layout, SDL-free and unit-tested (aspect correction: auto, square or 4:3 from a table of the modes a 4:3 tube showed and a new `System::setDisplayAspect`; whole multiples per axis or vertically only; overscan crop; zoom), with mouse and cursor mapping; (b) a presenter in `src/backends/platform/sdl3/` taking over every place a game picture is drawn. Done ([presentation.md](common/graphics/presentation.md)): `layoutPicture` and `SdlPresenter`, in place of SDL's logical presentation for 2D and 3D frames, overlays, the paused frame, the drawn cursor and the mouse; `aspect`, `integer_scaling=vertical`, `overscan` and `zoom` in the launcher, square pixels by default so no game changes; the window's size at the picture's shape. No engine calls `setDisplayAspect` yet | L | A1 |
| A4 | The 3D frame and an overlay of any size composed into one picture. Done ([presentation.md](common/graphics/presentation.md#what-reluva-supports)): at the frame's size, the overlay brought to it by the nearest pixel and blended over it, then scaled into the window as one; the render check compares it with its own blend, and overlays smaller and larger than the frame | S | A3, B2 |
| A5 | One table of in-game shortcuts with one on-screen toast, used by every track (filters, pixels, speed, recording); the screenshot key matched with its exact modifiers, which it isn't today. Done ([presentation.md](common/graphics/presentation.md#shortcuts-and-the-toast)): `shortcuts::Table` for Ctrl+F5, Alt+Enter, the screenshot and Pause, each with exactly its modifiers, and `shortcut_pixels` and `shortcut_aspect`, unbound by default; the toast drawn by the presenter. Filters, speed and recording add theirs when they come | S | A3 |
| A6 | The GPU post stage: sharp (area) and soft scaling, scanlines whose beam widens with brightness, and gamma-correct brightness and contrast: the one place GPU picture adjustments are made. Done ([presentation.md](common/graphics/presentation.md#the-gpu-post-stage)): `SdlPost`, a fragment shader the presenter draws the picture through on SDL's GPU renderer, for `shader_scaling`, `scanlines`, `brightness` and `contrast`, all off by default; the render check compares its pixels with the CPU's sums. The game's own 3D gamma ramp stays in its frame | M | A2, A3 |
| A7 | The basic tier: blend-mode scanlines, mask and vignette; sharp-bilinear by a whole-multiple prescale. Done ([presentation.md](common/graphics/presentation.md#the-basic-tier)): `SdlBasicLook`, on any renderer, for `pixels=prescaled`, `mask`, `vignette`, and `scanlines` where there's no post stage; all off by default | S | A3 |
| A8 | Screenshots as shown or as the game drew them. Done ([presentation.md](common/graphics/presentation.md#screenshots)): `screenshot_source`, `shown` (the window, the default) or `game` (what the presenter drew that frame, at its own size); the render check compares the game's picture of a 3D frame and overlay with its own blend | S | A3 |
| A9 | The CRT model: aperture grille, slot and shadow masks; curvature and rounded corners, with the mouse mapped through the same warp; vignette; convergence; VGA's double-scanned lines; presets (PC monitor, television, arcade, LCD). Two PRs: masks and presets, then curvature. Done ([presentation.md](common/graphics/presentation.md#the-crt-model)): `common/crt.h`'s grille, slot and shadow masks in both tiers, `convergence` and the vignette in the post stage, `double_scan`, `crt_preset`, and `curvature` and `corners` with the mouse and the drawn cursor through the same warp | L | A6 |
| A10 | Glow: bloom and halation. Done ([presentation.md](common/graphics/presentation.md#the-crt-model)): `bloom` and `halation`, a blurred copy of the picture added in the post stage | M | A6 |
| A11 | Passes on the source picture: composite colour bleed, phosphor persistence, interlace; and the slot renderer looks go in ([C9](#c-choosing-the-graphics-api-and-the-voodoo-look)), told by one `System` call that a frame is already "looked". Done ([presentation.md](common/graphics/presentation.md#the-crt-model)): `composite`, `persistence` and `interlace` in a source pass before the post stage, stepping with the game's frames; `System::setFrameLooked`, which C9's look heeds | M | A6 |
| A12 | Display filter profiles edited with sliders, as controller profiles are, with a live preview on the testbed's 320x200 pattern. Done ([presentation.md](common/graphics/presentation.md#display-profiles)): `display_profile`, the *Display Profiles* window, and `SdlLookPreview` drawing `common/test_pattern.h` through the presenter | M | A9, G1 |
| A13 | 8-bit frames expanded through their palette on the GPU rather than the processor. Done ([presentation.md](common/graphics/presentation.md#the-palette-on-the-gpu)): `palette_on_gpu` and `SdlIndexedPicture` | S | A6 |
| A14 | Black-frame insertion on 120 Hz and faster displays (experimental), the presenter's presents pacing the game. Done ([presentation.md](common/graphics/presentation.md#black-frame-insertion)): `black_frames`, under Advanced, needing vertical sync; the count by the display's rate and 60 or the game's Maximum FPS. G4's rational rates aren't needed for it; not verified on a real fast display | M | A3, G4 |

Settings, every game, layered as today: `fit`, `integer_scaling` (with a
new `vertical`), `pixels`, `window_scale` (to 8 and `auto`), `aspect`,
`overscan`, `zoom`, `display_filter` and its profiles, `brightness`,
`contrast`, `screenshot_content`, `motion_clarity`.

Limits:

- A mask needs output pixels: at 1080p a 3-pixel triad gives about 640
  across, a television's; a late-1990s monitor's 0.25 mm pitch needs 4K.
  Below 2 pixels a triad, the mask is left out.
- Scanlines need about 2.5 output pixels per line of the game. An XP-era
  1024x768 frame on a 1080p display can't show them; the presets fall
  back to mask, curvature and glow, and the toast says so.
- The full filter needs SDL's GPU renderer, Vulkan or Metal. Windows PCs
  without Vulkan get the basic tier until Direct3D 12 shaders are built
  ([Shared rules](#shared-rules)).
- Persistence and interlace on a 60 Hz panel are a style, not a CRT's
  motion; only A14 comes near that.
- 70 Hz VGA games judder on a 60 Hz display, unless it runs at 70 Hz or
  has variable refresh ([G4](#g-shared-services-and-other-ideas)).

Sources: published descriptions of CRT optics (the beam's spot, mask
geometry, faceplate curvature, phosphor decay; NTSC's bandwidths from
SMPTE 170M). Preset values are Reluva's own, and the page says no
libretro, crt-royale or ReShade shader was used.

### B. Higher resolution and anti-aliasing

One rule for every kind of game: the game's resolution is its *logical
size*, the size of its coordinates, its layout and anything it reads
back. Extra detail (the render scale) and samples (multisampling or
supersampling) live below it, and anything read back is resolved to it.
The HUD keeps its layout: an overlay of any size for engines on
`gfx::Renderer3D`, and for hosted games, what the processor drew patched
into the large picture as whole-pixel blocks.

There are three kinds of games:

1. **Engines drawing through `gfx::Renderer3D`** (`src/graphics/gfx3d.h`):
   the render scale is inside the GPU renderer, so they need no code of
   their own.
2. **Hosted Direct3D and OpenGL**: the compute rasterizer
   (`src/emulation/x86/directx/gpu_raster.cpp`) draws its targets at K
   times their size. Generalising Jedi Knight's scene replay for every game
   was weighed and set aside: it covers only games that never read back.
   Direct3D 8 and 9's rules on what a program may lock make real
   multisampling safe there too, once they draw on the GPU's own pipeline
   ([F22](#f-xp-era-games-graphics-sound-films-and-installers)).
3. **Hosted Glide**: a renderer drawing a scaled copy beside the
   native one, so the frame buffer a game reads is exact.

| Item | What | Effort | Needs |
|---|---|---|---|
| B1 | `GraphicsCapabilities` on `MetaEngine` and one set of graphics keys (a capability-gated Graphics page), with multisampling 2, 4 or 8 and texture quality (forced trilinear, anisotropy, LOD bias, applied in `draw.frag` as Metal's samplers have no bias) for every Renderer3D engine. Done ([graphics-options.md](common/graphics/graphics-options.md)): `antialiasing` (Jedi Knight's key, its values kept), `texture_filtering`, `anisotropy` and `lod_bias` on a Graphics page for the eight games drawn through the renderer; `gui.unit.key_register` checks each shared key's values wherever they're used, and each engine's own keys across its games. Two engines' own rows may still share a name for different things (`drawing`, `framerate`, the Star Trek engines' volumes); not run on Metal | M | the [key register](#shared-rules) |
| B2 | Renderer3D's overlay of any size; Sith and NFS stop enlarging theirs. Done: an overlay of another size is brought to the frame's size on the GPU, by the nearest pixel, before it's scaled into the window, so it looks as one the engine enlarged by whole pixels itself would, in every *Pixels* mode; the render check compares it with one enlarged on the processor. A HUD scaling of its own (`hud_scaling`) is still to come | S | |
| B3 | One list of display modes, with more, widescreen and the desktop's own (from `System::desktopMode`), offered per game through `EnumDisplaySettings`, DirectDraw and Direct3D 8. Done: `MediaLibraries::Machine::displayModes` adds later monitors' sizes, up to the desktop's, to the lists Windows and DirectX offer, each mode before the first that sorts after it; every form of `EnumDisplaySettings` reads one list, and DirectDraw lists the pitch its surfaces have (at Jedi Knight's 854 wide too). LEGO Alpha Team offers it as `display_modes`, with the mode its `Game.txt` keeps always offered, untried in the game; Jedi Knight keeps its own widescreen setting, as it saves the mode chosen as its place in the list ([display modes](common/x86/windows.md#display-modes)). The video memory said (C7) is still 32 MB | S | |
| B4 | `System` keeps the picture's size apart from its logical size. Done ([presentation.md](common/graphics/presentation.md#how-it-works)): `System::init3DScaled` takes the frame's size and the game's; the presenter, the window's multiples, the `auto` shape and the mouse go by the game's. Jedi Knight and NFS III use it, and Jedi Knight no longer divides the mouse back itself; neither game was run with it here, only the render check | S | A3 |
| B5 | Render scale inside the GPU renderer, 1x to 4x or "as the window", for every Renderer3D engine; Sith and NFS move onto it. Done ([graphics-options.md](common/graphics/graphics-options.md)): *Render Scale* on the Graphics page (`renderscale`, their stored 1 to 4 kept, and `window`), each game's default by `GraphicsCapabilities` (2 for Jedi Knight, Mysteries of the Sith and NFS III); the renderer draws the game's pixels into a larger frame and brings captures back to the game's size. Neither Jedi Knight nor NFS III was run with it here, only the render check | M | B1, B2, B4 |
| B6 | The compute rasterizer's GPU copies keyed by their guest memory block, so they follow a flip, with rows brought back by a set rather than one range. Done ([directx.md](common/x86/directx.md#drawing-on-the-gpu)): a copy is found by its memory's address and layout, kept while that memory is still the surface's or another buffer's of its chain, and each run of drawn rows comes back on its own; `DirectX::gpuTraffic` counts the bytes, and `common.unit.direct3d` checks a double-buffered chain sends nothing again after its two copies. No game was run with it here | M | |
| B7 | Supersampling and render scale on the compute rasterizer, resolved at every read, staged: colour only; then depth and the processor's patches; then every fallback. Done, the stages together ([directx.md](common/x86/directx.md#drawing-on-the-gpu)): `DirectX::supersampling` draws colour and depth at K times (1 to 4, at most 2²³ samples a surface), each read resolving them (colour the mean, depth the middle sample), and each pixel the processor changed, whatever drew it, sent as a block. LEGO Island offers it as *Supersampling* (`supersampling`) on a Graphics page of its own. The render scale's larger picture is B8's, which presents the samples; a copy between two surfaces the GPU keeps still goes by the source's resolved pixels | L to XL | B6 |
| B8 | Hosted Direct3D and OpenGL frames presented at their detail, the gamma ramp applied in the post stage. Done for Direct3D ([directx.md](common/x86/directx.md#drawing-on-the-gpu), [presentation.md](common/graphics/presentation.md#frames-finer-than-the-picture)): `DirectX::presentDetail` gives each frame the primary's samples, kept through the processor's copies onto it, and leaves its gamma ramp to the host; `System::initGraphicsScaled` shows them, and `System::setGammaRamp` applies the ramp in the post stage. LEGO Island uses both with supersampling. OpenGL draws on the processor at the window's size, so it has no finer frame to show until it draws on the GPU | L | B7, A6 |
| B9 | Games' own anti-aliasing requests (Direct3D 8's multisample types, Direct3D 6 and 7's full-scene anti-aliasing) answered by supersampling. Done in DirectX ([directx.md](common/x86/directx.md#drawing-on-the-gpu)): `DirectX::antialiasing` offers both and draws them supersampled on the GPU. No engine sets it yet, so the launcher has no row for it: LEGO Island never asks, and the windows engine's games draw on the processor | S | B7 |
| B10 | Glide at higher resolution and with ordered-grid supersampling, the board the game sees unchanged. Done ([glide.md](common/graphics/glide.md#drawing-finer)): `scale=` and `samples=` (`glide_resolution`, `glide_supersampling`) draw each pixel as samples on the GPU backend, the program reading their mean and its writes kept as blocks; NFS's play page shows the finer picture, the DOS machine and a hosted program's Voodoo the board's size | L | C3 |
| B11 | Glide's rotated-grid FSAA, like the Voodoo5's, with sample positions of Reluva's own. Done ([glide.md](common/graphics/glide.md#drawing-finer)): `rotated=2\|4` (`glide_rotated_grid`) draws that many layers on the GPU backend, each triangle at its layer's offset, the pixel their mean; NFS offers it | M | B10 |
| B12 | Texture overrides on the Direct3D and OpenGL rasterizers: LOD bias (S), true trilinear (M), per-pixel LOD on the GPU (M). Done ([directx.md](common/x86/directx.md#texture-detail)): `DirectX::textureDetail` moves mipmapped textures' level and blends their two nearest, a triangle's level on the processor and each pixel's on the GPU; the windows engine offers *Texture Filtering* and *Texture Detail* (`GraphicsCapabilities::textureDetail`), the rasterizers having no anisotropy. The game's own `MIPMAPLODBIAS` is still not done | S to M | |
| B13 | Morphological anti-aliasing of Renderer3D frames before the HUD, written from Reshetov's 2009 MLAA paper and Jimenez et al.'s 2012 SMAA paper, the papers' text only. Done ([graphics-options.md](common/graphics/graphics-options.md)): *Edge Smoothing* (`edge_smoothing`) on every Renderer3D game's Graphics page, three passes on the GPU before the overlay | L | B5 |
| B14 | A mask of what the processor drew, so B13 and the filters leave a hosted game's HUD alone. Done ([directx.md](common/x86/directx.md#drawing-on-the-gpu), [graphics-options.md](common/graphics/graphics-options.md#how-it-works)): `DirectX::markDrawn` marks each frame's pixels the GPU drew, copies of the processor's pixels not among them; LEGO Island's *Edge Smoothing* gives the mark to `System::setFrameMask`, and SDL's post stage smooths around it. The CRT filters still take the whole picture, HUD with it, as a tube did | M | B7, B13 |
| B15 | Later, each when a game needs it: Direct3D lines and points on the GPU kernel; 32-bit colour inside 16-bit targets (opt-in, not authentic); sharp 2D quads under a render scale (a heuristic); one GPU device for compute and presentation (L); OpenGL's multisample extensions. Sharp 2D done for Need for Speed III, whose menus and text blurred at its default render scale of 2 ([graphics-options.md](common/graphics/graphics-options.md#how-it-works)): `sharp_2d` draws what `ThrashGpu::flatPicture` marks as a flat picture by the nearest texel. Lines and points: none drawn by LEGO Island, the Flight Unlimited demo or the UT2003 demo, counted at the rasterizer. OpenGL's multisample extensions: no game's files name them. The rest wait for a game | S to L | B7 |

Settings: `renderscale`, `antialiasing` (`off`, `2`, `4`, the values Sith
stores, and a new `8`, which Sith reads as 4 until B5 moves it) with
supersampling under a key of its own,
`texturefilter` (NFS's key), `anisotropy`, `lod_bias`, `post_antialiasing`,
`hud_scaling` (following `pixels` unless set), `display_modes`.

Limits:

- Games drawn by the processor can't be scaled: the software rasterizer,
  8-bit and Ramp Direct3D, DirectDraw-only and GDI games. Hosted
  Direct3D's GPU path is used only by LEGO Island today.
- What the processor draws (locked surfaces, GDI text, Glide's frame
  buffer writes) is enlarged by whole pixels.
- A HUD drawn as Direct3D quads scales with the scene, and may soften.
- Real multisampling is only where the GPU's own pipeline draws; compute
  paths supersample, at K² the cost, capped by a pixel budget.

Sources: Microsoft's DirectX SDK documentation for what may be locked and
read; 3dfx's documents for Glide; the two papers for B13.

### C. Choosing the graphics API, and the Voodoo look

Four separate questions, each with its own shared key:

1. **API**: which renderer the game's own program uses (`renderer`:
   `auto`, `software`, `direct3d`, `glide`, `opengl`, keeping NFS's key and
   values, and engine extras like NFS's native THRASH).
2. **Card**: what Reluva presents to it (`glideboard` for the 3dfx board,
   `display_card` for the DirectDraw and Direct3D card).
3. **Drawing**: where Reluva rasterizes (`drawing`: `gpu` or `processor`,
   LEGO Island's values; Sith's `software` is moved to `processor` once, by
   library maintenance).
4. **Look**: what the card's output does (`glide_video_filter`, the other
   `glide_` keys, `d3d_dither`, `frame_look`). The CRT filter comes after.

The game still chooses its renderer. Reluva can only present a machine
(which libraries and devices exist) and, where a game must be told, write
its own setting: a registry value, an INI answer, a command line, or which
program to start, each fact from the game's files.

| Item | What | Effort | Needs |
|---|---|---|---|
| C1 | The Voodoo2, Banshee and Voodoo3 video output filter, at the board's native resolution, before any scaling; off by default. The registers that define it are cited from 3dfx's specifications first; where they don't give the kernel, it's Reluva's reading, marked so. Done ([glide.md](common/graphics/glide.md), Video filter), but for the 4x1 tap filter, whose weights aren't given | S | |
| C2 | Glide's overrides for players, at Glide's state choke points: the board as a choice list (with SLI), forced filtering, LOD bias, dither, gamma. NFS's held `grTexFilterMode` becomes one of them. Done ([glide.md](common/graphics/glide.md#the-players-overrides)). NFS leaves the LOD bias to `reluva.ini`, as NFS III's textures have one level. SLI is told to the program and doubles the memory the checks allow, but draws nothing differently | S | |
| C3 | One Glide card set-up for every host, the hosted Voodoo on the GPU, made lazily at the first `grSstWinOpen`. Done: `glide::drawAs` and `Machine::voodooDrawing`; NFS III's host keeps its own one library, as its records need | S | |
| C4 | The renderers a program offers, found from what it imports and names, as a section of the compatibility scan ([E13](#e-xp-era-games-the-processor-and-windows)). Done ([windows-needs.md](common/x86/windows-needs.md#the-renderers)): `WindowsNeeds::renderers`, each with its API as the `renderer` key's values, a version, its file and why; the DLLs a program loads by name are found by their names in its data or in an `.ini` beside it | S | E13 |
| C5 | The shared "Graphics API / 3D card" choice for hosted games, offered only where a game's record says it has more than one; NFS and LEGO Island moved onto it with their records unchanged. Done ([graphics-options.md](common/graphics/graphics-options.md#how-it-works)): the Graphics page's *Renderer* row, from `GraphicsCapabilities::renderers`; NFS III and NFS II SE (`renderer`, their stored values) and LEGO Island (its *3D Device*, `device`) on it, what each game is told unchanged. UT2003, the one hosted game [C4](#c-choosing-the-graphics-api-and-the-voodoo-look) finds two for, needs its `.ini` written to choose OpenGL, and isn't offered it yet | L | C3, C4, B1 |
| C6 | Direct3D's own 16-bit look: `D3DRENDERSTATE_DITHERENABLE` as an ordered dither into 16-bit targets, the same on the processor's paths and the GPU's. Done ([directx.md](common/x86/directx.md#into-16-bits)): `dither=game` (*16-Bit Dithering*), off by default; Retained Mode's `SetDither` reaches it, so LEGO Island offers it. OpenGL's `GL_DITHER`, and the windows engine's games, which aren't known to draw in 16 bits, wait | M | |
| C7 | Direct3D card profiles: identity, caps, texture limits and video memory. 3dfx's cards from 3dfx's documents; others only once a datasheet, or a DirectX Caps Viewer dump from an owned card, is recorded. A test of every caps answer's bytes comes first, so "generic" stays today's. Done ([directx.md](common/x86/directx.md#the-card)): `common.unit.direct3d_caps` records every caps answer of the generic card; `graphics_card` (*Graphics Card*, `-card`, with the other machine rows) offers the Voodoo Banshee and Voodoo3 from 3dfx's public specifications: name, PCI ids, 16 MB, 256-texel textures at 8 to 1, one or two textures, 16 bits only, no stencil, cube textures or transform, their texture formats, and Direct3D's refusals of what they couldn't draw. Voodoo4 and 5 wait, as 3dfx's documents of them are confidential; the cards' own driver strings aren't known | L | B3 |
| C8 | The board's video filter on hosted 16-bit frames (Direct3D on a "Voodoo3", say). Done ([directx.md](common/x86/directx.md#the-cards-video-filter)): with *Card's Video Filter* (`card_video_filter`, `-video-filter on`, off by default) and a Banshee or Voodoo3 chosen, a 16-bit primary is shown through `glide::videoFilter`, the 4x4 dither taken out where the player let the game have it; not under supersampling | S | C1 |
| C9 | An approximate Voodoo look for 32-bit hosted frames and native engines: 5:6:5 with the Voodoo's ordered dither, then the video filter, as a pass in A11's slot. Done ([presentation.md](common/graphics/presentation.md#the-crt-model)): *Renderer Look* (`renderer_look=voodoo`, off by default) in the source pass, at the picture's own pixels; frames with their card's look already (16-bit hosted primaries, Glide boards' output, NFS III's own 16 bits) say so through `System::setFrameLooked` and keep theirs | M | A11, C1 |
| C10 | MiniGL's identity (`3dfxgl.dll`: its strings, pixel formats, texture limit) and its 16-bit look. Done ([3dfx's MiniGL](common/x86/opengl.md#3dfxs-minigl)), from the copy Quake II's demo came with: its strings, extensions, 256 texels, pixel format calls and `3DFX_set_global_palette`; 5:6:5 and 16-bit depth, dithered by `GL_DITHER`, shown as the board's output through its filter, marked looked. The demo itself runs in the windows engine with its software renderer ([Quake II Test](engines/windows/games/quake2test/README.md)), on the machine's own network and a counter moving every microsecond; its OpenGL renderer plays on Reluva's OpenGL and on this MiniGL, which the windows engine gives a record with a Voodoo | M | |
| C11 | OpenGL drawn by the Glide pipeline, for exact Voodoo pixels from MiniGL games. Done ([drawn by the Voodoo's pipeline](common/x86/opengl.md#drawn-by-the-voodoos-pipeline)): with *MiniGL Drawing* (`minigl_drawing=glide`, off by default), the MiniGL's triangles go to the board's own pixel pipeline, over copies of the window's 16-bit buffers, with what the board can't draw left to Direct3D's pixel code between them; Quake II's test draws all of its frames this way. How 3dfx's MiniGL maps OpenGL's state isn't traced, so the mapping is the plain one | L | C10 |
| C12 | A Voodoo Graphics or Voodoo2 as a second DirectDraw device with a Direct3D driver of its own. Done, off by default ([a Voodoo as the second device](common/x86/directx.md#a-voodoo-as-the-second-device)): *Voodoo as Second Device* (`voodoo_device`, with the machine rows) lists the board past the primary display; made by its GUID, DirectDraw tells of its card and 16-bit modes, and its HAL's triangles are drawn by the board's pixel pipeline through C11's drawer, with what it can't draw left to Direct3D's code. No game here needs it, but LEGO Island plays on it, its *3D Device* offering the second driver's HAL, all its draws the pipeline's, specular highlights as a second pass | L | C7, C11 |
| C13 | DOS Glide (`glide2x.ovl`) on the same card; a register-level Voodoo for DOS games that link Glide in is XL, and has no allowed source yet. Done as D30 ([DOS Glide](common/dos/glide.md)); GTA's 3dfx demo plays | M | D7 |

Settings: `renderer`, `glideboard`, `display_card`, `drawing`,
`glide_video_filter`, `glide_texture_filter`, `glide_lod_bias`,
`glide_dither`, `glide_gamma`, `glide_resolution`, `glide_supersampling`,
`glide_rotated_grid`,
`d3d_dither`, `frame_look`, `minigl_colour`.

Limits:

- A real Voodoo dithers each write before blending, so layers of
  translucency build up grain. C9 quantizes once, at the end: close, not
  the same. Only a game's own Glide renderer gives the real thing.
- Card profiles copy documented caps and limits, not drivers' quirks or
  speed.
- Showing a game a Voodoo can wake Glide paths no game has used yet
  (`glide.dll` has never run a game).
- Not covered: the Voodoo4 and 5's 32-bit Glide, and the card makers' own
  APIs ([the Windows 95 plan](graphics-audio-plan.md#9-wing-dci-and-the-card-makers-libraries-done)).

Sources: 3dfx's Glide manuals and the Voodoo, Voodoo2, Banshee and Voodoo3
specifications (the Glide stand-in's sources already); Microsoft's
DirectX SDK documentation. The usual descriptions of the video filter
come from emulators and wrappers this project may not use.

### D. DOS games

Three ways were weighed:

1. **A DOS extender's services answered by Reluva, on the 32-bit
   processor and its JIT**: the game's LE image loaded by Reluva, its
   DPMI, DOS and BIOS calls answered by natives, the PC's devices modelled.
   It covers the zero-based flat programs of Watcom with DOS/4GW,
   PMODE/W and DOS32A (about 15 to 25% of DOS titles, but most of 1994 to
   1997's *(guessed)*), and DJGPP's later.
2. **Real mode on the 16-bit processor**, with Reluva's own DOS kernel:
   the VGA games of 1987 to 1993 (about 35 to 40%) and the EGA, CGA and
   Tandy games before them (about 25 to 30%) *(guessed)*.
3. **A whole PC, running a real DOS and the real extenders**: set aside.
   It's for the rest (booters, protected discs, compressed extenders,
   perhaps 5 to 10%), and costs the most.

The first comes first, as it gets a game playing soonest, on the fastest
processor; the second reuses its devices. A classifier
([D2](#d-dos-games)) run on a player's own library replaces the guesses
with counts.

The pieces: LE, MZ and COFF readers in `src/common/`; opt-in hooks on the
32-bit processor (interrupts, ports, `HLT`, segment bases, a live first
page), off for Windows programs; the PC's devices in a new
`emulation/pc` folder (a clock with an event queue, the port bus, the
8259A pair, the 8254, the 8042, CMOS, the 8237, VGA, VESA, Sound Blaster,
OPL, MPU-401, game port, 16550, speaker); DOS's services in a new
`emulation/dos` folder (files, interrupt 21h, DPMI, BIOS, mouse, MSCDEX,
IPX); and a `dos` engine with a table of games' records, found by their
files' signatures, plus an experimental record for a program a player
chooses.

**Phase 1: the first DOS game playing, without sound.**

| Item | What | Effort | Needs |
|---|---|---|---|
| D1 | One LE and LX reader and loader in `src/common/`, moved from Harbinger's two (`src/engines/stharbinger/tools/exe.cpp`, `src/engines/stharbinger/formats/resources.cpp`), their output on `DEEP.EXE` unchanged; compressed images refused, naming the packer; an `le-info` command for reluva-tool. Done: `src/common/le.cpp` ([LE and LX programs](common/le.md)) and `reluva-tool le-info`; left out are iterated and compressed pages (refused), the resource table, fixups to imports, and PMODE/W's compressed programs, whose mark isn't known | M | |
| D2 | A classifier of DOS programs (real mode, which extender, which format), to count a library. Done: `src/common/dos_program.cpp` ([telling DOS programs apart](common/dos-programs.md)) and `reluva-tool dos-classify`; its extenders' and packers' marks are guessed, unchecked on their programs, and left out are extenders it has no mark for (X32, Ergo's), stubs that don't name theirs, and booter discs | S | D1 |
| D3 | The 32-bit processor's DOS hooks: `INT n` and `IRET`, `IN` and `OUT`, `CLI` and `STI`, `HLT`, segment bases (blocks with a non-zero base interpreted), the first page live, and a way out of the cache's run loop after a time slice. Done: `Cpu::setDos` and `Cpu::run` ([DOS programs](common/x86/cpu.md#dos-programs)), off and unchanged for Windows programs; left out are privilege checks (gates' DPL, stack switches, error codes, the I/O bitmap), segments' limits and 16-bit segments, far calls, jumps and returns, and natives with a non-zero SS | M to L | |
| D4 | The PC's devices: the clock and scheduler (fixed rate for tests, or the wall clock), the port bus, both 8259As, the 8254, the 8042 with port 61h, CMOS. Done: `src/emulation/pc/` ([the PC's devices](common/pc/devices.md)), the board setting them up as a BIOS does and running the processor between their events, an OPL put on its bus; left out are special fully nested mode, the 8042's auxiliary device (the PS/2 mouse) and scan code sets 2 and 3 untranslated, port 92h, NMIs, and the speaker's sound | M | |
| D5 | DOS for 32-bit programs, in two PRs: a register-free file layer moved out of `src/emulation/x86/win16_files.cpp` (Win16 then uses it) and interrupt 21h; then a DPMI 0.9 subset (interrupt 31h), BIOS services and the BIOS data area, interrupt handlers on a stack of the host's as DPMI hosts use. Done: `src/emulation/dos/` ([DOS's files and interrupt 21h](common/dos/files.md), [the DPMI host](common/dos/dpmi.md), [the BIOS](common/dos/bios.md)), Win16 on its file layer, far calls, jumps and returns in the processor; left out are the FCB, memory and program functions, the console's input, sharing and locking, real-mode code (0301h-0304h, real-mode handlers), DPMI 1.0's functions, segment limits, disks, VESA's BIOS and other keyboard layouts | L | D3 |
| D6 | VGA's mode 13h, its DAC and retrace; VBE 2.0's 8-bit modes, linear and banked; the 4:3 aspect told to the presenter ([A3](#a-the-picture-scaling-and-crt-filters)), square until it lands. Done: [the VGA](common/pc/vga.md) in `src/emulation/pc/vga.cpp`, VBE's functions in the BIOS, the 4:3 aspect given for the presenter to take; left out are planar modes and Mode X (D19), text on the screen, the attribute controller's palette, panning and split screen, 8-bit DAC, direct colour, 4F04h and 4F0Ah | M | D4 |
| D7 | The machine, the `dos` engine, the launcher checklist, and a first game chosen before the phase starts. The game is Fable (Telstar, 1996), a DOS/4GW program on a CD. The machine is done ([the DOS machine](common/dos/machine.md)), with `reluva-tool dos-run` to run a program without a window; with MSCDEX's data CD and the parts of D12's mouse driver a game asks first, and `LDS` and its kin, `LAR` and `LSL` in the processor, Fable reaches its title screen. Done: [the `dos` engine](engines/dos/README.md), the machine in a window with its keyboard and mouse, the mouse's event handler (0Ch) called through the DPMI host, and `JCXZ` and `LOOP` with CX; [Fable](engines/dos/games/fable/README.md) recognised, imported from its CD or its install, through the launcher checklist, and recorded from its title menu into its first scene. Left out: saving, unchecked. Its sound came with D9 | L | D1 to D6 |

**Phase 2: sound.** D8: the OPL2 and OPL3 as a chip at ports 388h and
2x0h, with its timers, on Nuked OPL3 (S). Done as `OPLChip`
([the OPL chip](common/audio/opl.md)), and put on the port bus at any
base by D4's board, its time the board's; left for D7 is the machine
that mixes its sound. D9: the 8237 DMA and the Sound
Blaster DSP (2.0, Pro, Pro 2, 16) with its mixer and `BLASTER` (M). Done:
[the Sound Blaster and the DMA controllers](common/pc/sound-blaster.md),
in the DOS machine with its FM chip and the sound mixed for the `dos`
engine, which plays it; Fable's music and speech through HMI's SB16
driver; the DPMI host's frames for interrupts that come inside a
handler. Left out are ADPCM, the DSP's MIDI, E2h and E3h, recording
anything but silence, and the 16's other mixer inputs. D10:
the MPU-401's UART into the shared MIDI device
([G5](#g-shared-services-and-other-ideas)) (S). Done:
[the MPU-401](common/pc/mpu401.md) in the DOS machine, its UART's MIDI
played on Reluva's General MIDI synthesizer in the machine's time,
until G5's shared device and the player's choice of synthesizer come;
left out are the intelligent mode, its interrupt and MIDI in, and a
game to check it with, as Fable has no MIDI. D11: the machine's
settings (S). Done: [the machine's settings](engines/dos/README.md#the-machines-settings),
offered for every DOS game: `dos_cpu_speed` (as fast as possible, or held
to a Pentium's, a 486's or a 386's instructions a second at the wall
clock), `dos_sound_card` (the four Sound Blasters, the 16 with its
MPU-401, or none, Fable's `FABLE.CFG` written for each), `dos_memory`
and `midi_instruments`; the others wait for the items that add what
they set.

**Phase 3: the rest of a 1990s PC.** D12: the mouse (interrupt 33h), the
game port and interrupt 15h's 84h (S). Done: the mouse driver's other
functions (14h's swap, 15h to 17h's state, the page, language, largest
place, counter and range) on [the DOS machine's page](common/dos/machine.md),
[the game port](common/pc/game-port.md) timed in the machine's cycles,
84h, and the `dos_joystick` setting on the player's controller; left
out are the driver's cursor, its alternate handlers, the port's mirrors,
and a game to check them with. D13: text mode, with CP437 fonts
drawn by Reluva (box-drawing characters generated so lines join) (M).
Done: [text mode](common/pc/text-mode.md) in the VGA's picture, with
the attribute palette, the ninth dot, the cursor and the blink; GNU
Unifont's letters and symbols with Reluva's own box-drawing, shade and
block characters, in 16, 14 and 8 rows; the BIOS's ROM fonts and 11h,
its cursor in the CRTC, and DOS's console on the screen; left out are
the other font blocks, fonts written into plane 2 and mode 7's
underline. D14:
MSCDEX and CD drives with Red Book audio, on the shared file layer
([G13](#g-shared-services-and-other-ideas)) (M). Done:
[CD audio](common/dos/cd-audio.md): a disc's tracks from a cue sheet,
or ripped tracks from a folder, played, paused and resumed on the
machine's time, the Q channel, the channels' volumes, and mixed into the
machine's sound; and a CD's files from its image, on G13's layer. D15: VBE's direct-colour
modes, page flipping and protected-mode interface (S). Done:
[the VGA](common/pc/vga.md): VESA's 15-, 16- and 24-bit modes, the
display start in any mode's bytes and through the CRTC, and 4F0Ah's
32-bit code for the window, the display start and the palette; left
out are 32-bit direct colour and VBE 3.0's scheduled flips. D16: starting
32-bit child programs, DPMI exceptions, crash reports (S). Done:
[child programs and crash reports](common/dos/programs.md): EXEC's
32-bit children, bound or through `DOS4GW.EXE`, run while their
parent waits and ended as a DPMI client is; BOUND's exception 5; an
exception ending only the child it's in; and a report of where a
program was, kept in the game's saves; left out are real-mode
children and EXEC's other kinds. D17: "Add Other
DOS Program (Experimental)", with a tool that drafts a game's record (M),
under the one policy for unlisted programs ([Decisions](#decisions)).
Done as the tool alone, as that policy has it:
[`reluva-tool dos draft`](engines/dos/drafting.md) lists a game's
programs, chooses the one that's likely the game, drafts its variant's
signatures, its drives and its metadata, and runs it a while; no
launcher button.

**Phase 4.** D18: DJGPP's COFF programs (M). Done:
[DJGPP programs](common/dos/djgpp.md) load and start as their go32 stub
leaves them, with 16-bit protected-mode code for their exit, DOS's
system file table for `fstat`, 3306h and TRUENAME; Quake's shareware
release plays its first demo headless; left out are DJGPP children,
real-mode callbacks (D26) and the processor's cache for based segments. D19: planar VGA, Mode X and
EGA modes on the 32-bit processor, by catching stores and interpreting
while the latches matter (L). Done: [the VGA](common/pc/vga.md)'s four
planes behind its window, reached through the latches by every read and
write mode while chain 4 is off, Mode X's unchained modes and the
16-colour modes 0Dh, 0Eh, 10h and 12h drawn from them; Quake plays in
Mode X; left out are CGA's modes, 0Fh and 11h, and the BIOS's text in
graphics modes. D20: IPX over UDP and a null-modem over TCP,
moved once out of NFS (`src/engines/nfs/host/`) into shared network code
(M). Done: [the network links](common/net-links.md) in
`src/common/net_link.cpp`, which NFS's COM ports, modem and Winsock
now use; the DOS machine's [IPX](common/dos/ipx.md) and COM1 and COM2's
[16550 UARTs](common/pc/uart.md) on them; two copies of Quake play a
deathmatch over IPX; left out are ESRs (D26), SPX, the modem lines and
a modem, and a setting for the `dos` engine.

**Phase 5: real mode.** D21: real mode on the 16-bit processor (the
interrupt table, IRQs, `HLT`, `INS` and `OUTS`, A20) (M). Done:
[the 16-bit processor's real mode](common/x86/cpu16.md#real-mode):
segments as paragraphs, A20, the vector table with the host's handlers
in C++ to chain to, exceptions as interrupts, the external interrupt
with `STI`'s hold, `HLT` and a slice's run, `INS` and `OUTS`; left out
are the program's own switch to protected mode, single steps and the machine
around it (D22, D23). D22: MZ and COM
loading and the real-mode DOS kernel (M). Done: [DOS for real-mode
programs](common/dos/real-mode.md): MZ and COM loading, the PSP and
environment, memory control blocks, EXEC and overlays, ending and
staying resident, the vector table, and the rest of interrupt 21h
shared with the 32-bit machine; PKLITE and PKZIP's self-extractor run
whole on it; left out are FCBs, each program's own handles, upper
memory and the machine around it (D23). D23: the real-mode machine on
the same devices, with the PC speaker (M). Done: [the real-mode
machine](common/dos/real-machine.md): the 16-bit processor on the
board, the BIOS, the mouse driver and interrupt 21h shared with the
32-bit machine through `dos::Caller`, the BIOS's vectors and its ROM's
code for 08h, 16h and 33h, A20 off at the start, [the PC
speaker](common/pc/speaker.md) and a Sound Blaster, and `reluva-tool
dos-real-run`; Companions of Xanth plays its introduction on it; left
out are planar video (D25), EMS and XMS (D24), and a window. D24: EMS 4.0 and XMS 3.0 (M). Done:
[XMS 3.0](common/dos/xms.md) and [EMS 4.0](common/dos/ems.md) on the
real-mode machine, each when asked: XMS's blocks past the high memory
area, moves, locks, the high memory area and A20 through the keyboard
controller; EMS's pages in a frame at E000h, its maps, names and 57h's
moves; and the BIOS's 15h 87h; left out are upper memory, EMS's 55h,
56h and 5Bh, and a game that uses them.
D25: EGA and VGA planes, CGA, Tandy and PCjr, the SN76489, on the 16-bit
processor (L). Done: the VGA's planes, Mode X and 16-colour modes on
the real-mode machine through a device's memory on [the 16-bit
processor](common/x86/cpu16.md#real-mode); CGA's modes 4-6 and mode
11h on [the VGA](common/pc/vga.md), with the BIOS's palettes; a PCjr or
Tandy 1000 when asked, with [its video](common/pc/tandy-video.md)'s
modes 8, 9 and 0Ah, pages and gate array, and [the
SN76489](common/pc/sn76489.md); left out are mode 0Fh, the PCjr's own
memory layout, the later Tandys' modes, and a game that uses them. D26: real-mode callbacks for 32-bit programs (M). Done: [DPMI's
callbacks](common/dos/dpmi.md#callbacks), 0303h and 0304h, reached by
0301h, 0302h and 0300h, by interrupts reflected to real mode, and by the
mouse driver's handler and IPX's ESRs; a procedure chaining to a
vector's old handler; Quake gets the one it asks for; left out is
real-mode code itself, and a game that calls one.

**Phase 6, each by a game that needs it.** D27: 16-bit protected-mode
extenders (L). Done: [a DPMI host for 16-bit
programs](common/dos/dpmi16.md) on the real-mode machine, when asked:
2Fh's 1687h and its entry, the processor's switches between modes, and
interrupt 31h's descriptors, DOS memory, vectors, exceptions, real-mode
calls and callbacks, raw switches and XMS's memory past 1 MB; checked
by a hand-written program, as no game here needs it; left out are
32-bit programs and DPMI 1.0. D28: the Gravis UltraSound with the player's own patches
(L). Done: [the UltraSound's GF1](common/pc/ultrasound.md) on both DOS
machines, when asked: its 32 voices, their loops, ramps, pans and IRQs,
its memory poked or filled by DMA, its timers, `ULTRASND`, and the
player's patches as a drive `ULTRADIR` names; Quake and Fable play
through it; left out are recording, its MIDI port, the MAX's codec, and
a `dos_sound_card` choice for it. D29: saving the whole machine, for Continue Game (L: Nuked OPL3's
state holds pointers, and the code caches are dropped and rebuilt).
Done: [saved machines](common/state.md) on both DOS machines, every
device, DOS's services and open files kept and put back, ending as a
run never cut; the `dos` engine keeps the machine on quitting with
`dos_keep_machine` and offers it to Continue Game; refused while on the
network or in a DPMI callback; held MIDI notes are lost. D30:
DOS Glide ([C13](#c-choosing-the-graphics-api-and-the-voodoo-look)).
Done: [DOS Glide](common/dos/glide.md), the 32-bit machine serving
`GLIDE2X` from Reluva's Glide 2, both as a program's imports by name and
through DOS/16M's module loader (`LINEXE_LOADMODULE`,
`LINEXE_GETPROCADDR`), the monitor showing the Voodoo while its window is
open, 16-bit LE objects with segments of their own, and `dos-run -glide`
and `-keys`; refused are ordinals, Watcom's register convention and
saving once Glide is used. GTA's 3dfx demo plays on it; no game's record
uses it yet. D31:
Phar Lap's `.EXP` and PE programs under DOS extenders (M). Done for
flat P3 programs: [their format](common/p3.md), packed or not, and
[Phar Lap's programs](common/dos/pharlap.md) on the 32-bit machine,
TNT's AH=25h system calls, its 48h and 49h, the first megabyte's
selector and EXEC's block made of the DPMI host's functions; and the
processor's stack instructions with an operand-size prefix and 16-bit
addresses in 32-bit code. Transport Tycoon's demo reaches its menu,
silent, as its real-mode sound drivers aren't run. Left: PE programs
under TNT, segmented P3 and P2 programs, and a game's record. PE
programs wait for a game: of the programs here, the one bound to
Phar Lap's stub is the demo's P3, and what a PE under TNT asks of the
Win32 calls TNT gives on DOS only a program shows.

Settings: `dos_cpu_speed` (8088 to Pentium, or `max`), `dos_idle`,
`dos_sound_card`, `dos_memory`, `dos_svga`, `dos_mouse`, `dos_joystick`,
`dos_cd`, `dos_ipx`, `dos_serial`; MIDI through G5's shared device and
`midi_instruments`; `aspect` from [A](#a-the-picture-scaling-and-crt-filters).

Tests: DOS programs built from Reluva's own sources (LE, COFF and MZ test
images, made by a script and committed, as
`tests/common/x86/build_testdll.sh` makes the x86 tests' DLL), which
start, call each service and end; the devices' timing against their datasheets.

Limits:

- No real BIOS or DOS: programs that jump into ROM, checksum it, walk
  DOS's internals or boot from a floppy won't run. There's no
  `COMMAND.COM`: a batch file is read only for the program it starts.
- Timing is by instructions, not cycles, so early games' timing loops
  may run off.
- Changes of palette or registers part-way down a frame aren't shown.
- MT-32 music plays as an approximation in General MIDI, or on the
  player's own MT-32 by MIDI passthrough
  ([G10](#g-shared-services-and-other-ideas)). There's no public account
  of its synthesis to write one from.
- The PC's RDTSC and CPUID follow its clock and a CPU profile
  ([E2](#e-xp-era-games-the-processor-and-windows)); keyboards other than
  the US layout are to be added to the BIOS's keyboard handler.

Sources: Intel's SDM and the 8259A, 8254 and 8237A datasheets; Ralf
Brown's Interrupt List (already used for Win16); the DPMI 0.9
specification; IBM's description of the LX format; VESA's VBE 2.0 and 3.0
specifications; IBM's VGA technical reference; Creative's Sound Blaster
hardware programming guide; Yamaha's OPL2 and OPL3 datasheets; Roland's
MPU-401 technical reference. Not DOSBox, PCem or 86Box.

### E. XP-era games: the processor and Windows

The machine becomes data: a CPU profile (vendor, model, brand string,
feature bits, clock rate), a Windows version, and a system profile (memory,
address space, stacks, environment, registry). A "legacy" profile answers
as today, bit for bit; a named profile is offered only when every feature
it reports is implemented, and a test runs one instruction for each.

**Phase 1: identity and the cheap Windows gaps.**

| Item | What | Effort |
|---|---|---|
| E1 | CMPXCHG8B, and a test that every feature CPUID reports runs. Done | S |
| E2 | CPU profiles: CPUID, `IsProcessorFeaturePresent`, `GetSystemInfo`, the processor's registry key, RDTSC by its clock rate; Pentium MMX to Athlon 64. Done to the Athlon XP: profiles from the Pentium to the Pentium 4 and the AMD-K6, the Pentium III's with E17, Northwood's and Prescott's with E19, the K6-2's, K6-III's, Athlon's and Athlon XP's with E20. The Pentium II's models 5 and 6, the earlier Athlons, the Duron and the Athlon 64 [wait](common/x86/cpu-profiles.md#processors-not-offered-yet) for their leaves to be typed in | S |
| E3 | A program's own faults through its exception handlers, opt-in per game, with the x87 in `CONTEXT` and vectored handlers; interrupts 2Ah to 2Eh as Windows treats them. Done ([exceptions.md](common/x86/exceptions.md#the-programs-own-faults)): `raiseFaults`, the `windows` engine's `kRaiseFaults`, with the x87 and SSE state in the `CONTEXT` (E17, E18); vectored handlers with the XP-era calls; `INT 2Ah` and `2Dh` and CD 03 as published, any other `INT n` an access violation. What XP does with 2Bh, 2Ch and 2Eh from user mode, and Windows 9x with any, isn't settled, and no game's record asks for faults yet | M |
| E4 | The cache's blocks carrying on across prefixes and 0F instructions (prefixes only while every segment base is zero, for [D3](#d-dos-games)). Done ([cpu.md](common/x86/cpu.md#what-reluva-supports)): an instruction run from its bytes, by its prefixes or as a 0F one with no handler, no longer ends its block unless it may go elsewhere, change a segment register, read the count or touch when interrupts come; its length the disassembler's. Such instructions are still run from their bytes each time; handlers of their own for them are left out | M |
| E5 | Counters of where the emulated instructions go, per game. Done: `RELUVA_COUNT=1` or `Cpu::setCounting`, each path's instructions, those run from their bytes by opcode, the blocks decoded and the natives' calls, written as a process ends ([cpu.md](common/x86/cpu.md#counting-where-the-instructions-go)); time in natives and runs of each block are left out | S |
| E6 | A Windows version profile, 95 to XP SP2, feeding `GetVersionEx`, `VerifyVersionInfo` and the runtimes. Done; the Windows folders are the same under every version, the registry's defaults and the environment following them (E8) ([windows.md](common/x86/windows.md#what-doesnt-follow-the-version)) | S |
| E7 | VERSION.dll for every hosted game. Done; the system's DLLs have no version, and without a Windows version `LoadLibraryA("version.dll")` finds it only once something of it is imported (E11 finds it under a version) | S |
| E8 | The registry's system defaults, `.reg` files read and written, the registry kept between runs, the environment block. Done, under a Windows version ([windows.md](common/x86/windows.md#the-system-under-a-version), [reg-file.md](common/x86/reg-file.md)): defaults for the version's keys, DirectX's and the shell's folders, the shell's folders and the environment by the version, and `keepRegistry` for a host to ask for. No host asks for it yet, and Jedi Knight's and LEGO Island's keep their own records; `HKCU\Control Panel`, the environment's keys in the registry, `REG_EXPAND_SZ` expanded on reading, and the Windows and system folders by the version (NT's `system32`, `WINNT`) are left out | M |
| E9 | Static TLS, TLS callbacks, NT's thread block. Done, under a Windows version's loader; `DLL_PROCESS_DETACH` isn't sent ([windows.md](common/x86/windows.md#the-threads-block-and-static-tls)) | S |
| E10 | Memory as a game expects: reported RAM, large reservations, 2 GB of address space, stack sizes; the emulated memory sized by the profile and committed as it's used on Windows, where it's all committed up front now. Done, under a memory profile, the launcher's *Memory* ([windows.md](common/x86/windows.md#memory-under-a-profile)): 16 MB to 3 GB reported, pages reserved and committed as `VirtualQuery` tells, the 2 GB of addresses as the emulated memory, given back to Linux as it's freed, and stacks as the EXE and `CreateThread` ask. Committing as it's used on a Windows host is left out, as the host's `ReadFile` into pages not committed fails rather than faulting; so are 4GT's 3 GB, pages' protection and guard pages | M |
| E11 | Stand-ins found by `GetProcAddress`, forwarders, ordinals, a budget of natives. Done, under a Windows version's loader ([windows.md](common/x86/windows.md#what-getprocaddress-finds)); delay-loaded imports, a forwarder to a DLL not loaded yet and `LoadLibraryExA`'s flags are left out, and every library at once takes twice the natives' usual room, which no host makes yet ([the budget](common/x86/windows.md#the-budget-of-natives)) | S |

**Phase 2: one host for every hosted game.**

| Item | What | Effort |
|---|---|---|
| E12 | `Win32Process::loadProgram`: an EXE and all its DLLs. Done ([windows.md](common/x86/windows.md#executables)): from the program's folder, each DLL after those it imports from and started in that order, those stood in for left out; a loop of DLLs fails the load, and the engines that give their DLLs by name keep doing so | S |
| E13 | One compatibility scan, the `windows-needs` command for reluva-tool: every import, interface, instruction set and renderer, with a verdict. It grows from `src/emulation/x86/media_needs.cpp`, and C4's renderers are a section of it. Done ([windows-needs.md](common/x86/windows-needs.md)): every import of the program and the game's DLLs, each stood in for, with the part a host turns on, the game's or missing; IDs, Direct3D's device types and named libraries as hints; a verdict. The instruction sets are E16's, and the renderers beyond the device types are C4's | S |
| E14 | One runner, `x86::HostedProgram`, for the program thread, input, pause and frames each hosting engine writes for itself today. Done ([hosted-program.md](common/x86/hosted-program.md)): LEGO Island's, LEGO Alpha Team's and Sith's players are made on it; Scooby-Doo's, which composes its windows and paces its input by the program's clock, and Need for Speed's play page wait for hooks it hasn't yet | M |
| E15 | A `windows` engine driven by per-game records (its files' signatures, CPU and Windows profiles, settings, what it needs), for games with no engine-specific work. Done ([the engine](engines/windows/README.md), [records](engines/windows/records.md)): a record per release (its files, program, parts by the scan's names, Windows release, memory, registry values, launcher fields) and a host that builds and runs its process on E14's runner, the game folder as drive C: with its writes in the saves; its first game is [Flight Unlimited's demo](engines/windows/games/flightunlimiteddemo/README.md), its office, tour and quitting, flying not reached yet. The CPU profile is the player's setting, as E2 gave it, not the record's | L |
| E16 | SIMD in the disassembler, and a scan of which instructions a program uses. Done ([disasm.md](common/x86/disasm.md), [windows-needs.md](common/x86/windows-needs.md#the-instruction-sets)): MMX and its extensions, 3DNow! and its, FXSAVE, SSE, SSE2 and SSE3, each instruction with its set, compared with capstone; the scan counts each set's instructions, followed from where the code is entered and swept, with what Reluva's processor runs. SSSE3 and later wait for a game that needs them | M |

**Phase 3: SSE.** E17: SSE in the interpreter, with XMM registers and
MXCSR in the processor, the thread context and `CONTEXT`, and FXSAVE (L).
Done ([cpu.md](common/x86/cpu.md#what-reluva-supports)): SSE and its
MMX-register instructions, MXCSR's modes, flags, flush to zero and NaN
rules written out, FXSAVE and FXRSTOR, the extended registers in a
`CONTEXT`, the Pentium III's profile, all off unless a game is given it,
and compared with the host's SSE.
E18: XMM state across threads and handlers, and the runtimes' control
words (S). Done ([exceptions.md](common/x86/exceptions.md#the-programs-own-faults),
[windows.md](common/x86/windows.md)): each thread its own SSE state, the
x87's registers in `FloatSave`, a handler's changes to both units taken
when it goes on, and `_controlfp`, `_control87`, `_statusfp`, `_clearfp`
and `_fpreset` over MXCSR too where there's SSE2. E19: SSE2 and a subset of SSE3 (L). Done
([cpu.md](common/x86/cpu.md#what-reluva-supports),
[cpu-profiles.md](common/x86/cpu-profiles.md)): SSE2's doubles,
conversions and integer instructions on the XMM registers, SSE3 but
MONITOR and MWAIT, DAZ in MXCSR, the Northwood and Prescott Pentium 4
profiles, and compared with the host's SSE2 and SSE3. E20: 3DNow!, its extensions
and AMD's MMX additions (S). Done ([cpu.md](common/x86/cpu.md#what-reluva-supports),
[cpu-profiles.md](common/x86/cpu-profiles.md)): the K6-2's 3DNow!, the
Athlon's additions and AMD's MMX extensions, from AMD's manuals, and the
K6-2, K6-III, Athlon and Athlon XP profiles. E21: the JIT's breadth: more instructions
native, return prediction, direct links, inline caches, in several PRs
(L). Done ([jit.md](common/x86/jit.md#what-reluva-supports)): an inline
cache on each indirect jump, call and return, a stack of 32 guessed
returns, and the 16-bit operations, MOVZX and MOVSX, IMUL, the 32-bit
shifts by CL, SETcc, LEAVE, CDQ, FCHS and FABS made; on Alpha Team's
route the dispatch's lookups fall by 70% and the handlers' calls by 78%,
the instructions and frames unchanged. Rounding to nearest uses the host's IEEE arithmetic, which gives the
same result everywhere; directed rounding, DAZ, FTZ and x86's NaN rules
are written out.

**Phase 4: the rest of XP.** E22: overlapped I/O and APCs (S). Done
([windows.md](common/x86/windows.md#windows-xps-calls-providexpcalls)):
a drive's files read and written at the `OVERLAPPED`'s offset,
`ReadFileEx` and `WriteFileEx`, `CancelIo`, `QueueUserAPC`, and the
alertable waits, `SignalObjectAndWait` among them, running a thread's
routines. E23:
waitable timers, timer queues, completion ports, fibers (M). Done
([windows.md](common/x86/windows.md#windows-xps-calls-providexpcalls)):
timers with their routines, a timer queue's thread, ports posted to by
overlapped I/O, and fibers switching stacks. E24: the
Visual C++ 2003 and 2005 runtimes and activation contexts (M; L for 2005
games, as `msvcp80.dll` comes inside `vcredist_x86.exe`, which needs
[F10](#f-xp-era-games-graphics-sound-films-and-installers) and F17).
Part done
([windows.md](common/x86/windows.md#visual-c-2005s-runtime-msvcr80)):
MSVCR80 with the secure functions and the invalid parameter handler, and
activation contexts from manifests, and MSVCP71 as our own DLL, with its
layouts measured from Star Trek: Legacy's code
([msvcp71.md](common/x86/msvcp71.md)). MSVCP80 waits for a game that
imports it, to measure its classes' layouts from. E25:
OLEAUT32 and `OleLoadPicture` (M). Done
([windows.md](common/x86/windows.md#windows-xps-calls-providexpcalls)):
BSTRs, VARIANTs and safe arrays by name and ordinal, and `OleLoadPicture`'s
`IPicture` over ole32's stream on a global block. E26: COM servers from the game's own
DLLs (S). Done
([windows.md](common/x86/windows.md#windows-xps-calls-providexpcalls)):
`CoCreateInstance`, `CoGetClassObject` and `CLSIDFromProgID` find a class's
DLL in the registry and ask it for the class's factory. E27: TrueType text in GDI, on the TrueType rasterizer there is
(M). Done ([windows.md](common/x86/windows.md#windows-xps-calls-providexpcalls)):
Liberation's stand-ins for Arial and Times New Roman, and the program's own
fonts from `AddFontResource`, measured and drawn by GDI's text calls. E28: running other programs: launchers, restarts, `ShellExecute`
(M). Done ([windows.md](common/x86/windows.md#programs-a-program-starts)):
`CreateProcess`, `WinExec` and `ShellExecute` start a program that runs
when waited for, or after the program ends, in the `windows` engine with
the XP-era calls; web pages and documents go to the engine, which opens
none. E29: raw input (S). Done
([windows.md](common/x86/windows.md#windows-xps-calls-providexpcalls)): the
mouse and keyboard registered, their input as `WM_INPUT` and `RAWINPUT`,
read one by one or as a buffer, and `RIDEV_NOLEGACY`. E30 and E31: SIMD in the cache's handlers (M)
and native in the JIT (L), the host's MXCSR flags kept apart from the
guest's. E30 done ([cpu.md](common/x86/cpu.md#the-decoded-instruction-cache)):
every SIMD instruction decoded once, without ending its block, and
handlers of their own for the commonest moves and logic; a loop of them
runs in half the time. E31 done
([jit.md](common/x86/jit.md#what-reluva-supports)): those handlers' moves
and logic, and SSE's and SSE2's arithmetic but for compares and
conversions, made as the host's own instructions, guarded so the handler
takes any case they don't cover; the guest's MXCSR modes held in the
host's only over a stretch of arithmetic, its flags merged after. E32: the first 2003 to 2005 game, on a record (L). E32 done
([the game](engines/windows/games/ut2003demo/README.md)): Unreal
Tournament 2003's demo, on the `windows` engine's record, through its
intro and menus to a match against bots. It needed a Pentium III,
512 MB and the larger room for natives; the calls it imports that
weren't there, given an address only when imported; and
`LoadLibraryA` giving a module already loaded for its path.

**Phase 5.** E33: a game's hot functions run as natives, when their bytes
match (S). Done ([replaced-functions.md](common/x86/replaced-functions.md)):
the counts sample where the instructions run, every 9,973, by module
and offset; a record names a function by its module, place, length and
the MD5 of its bytes as in the file, and a host function runs in its
place while its bytes stay so, its own where the host function
declines. Unreal Tournament 2003's demo has its copy of memory
replaced, for 4% to 16% more frames. Its OpenAL mixer, the most
sampled, waits: a host function for it would have to give the same
floating-point results. E34: the x86-64 JIT on macOS, and a measurement under Rosetta 2
(M). E34 done ([jit.md](common/x86/jit.md#on-macos)): the JIT on Intel
Macs and Intel builds, its frame given to macOS's unwinder by its FDE
and its buffer asked for with `MAP_JIT` first; `reluva-tool x86-bench`
to compare machines; CI's macOS job builds for x86-64 too, and runs the
tests and the benchmark under Rosetta 2. On its Apple M1 the made code
ran integer loops 4.08 times as fast as the loop under Rosetta (3.43
on ARM64), but SIMD 0.06, so SSE's arithmetic calls its handlers in a
translated process. The macOS tests' Winsock failures came from Linux's
loopback timing in the tests (bytes and resets there when the call
returns; a port bound but not listening refused at once), and pass on
macOS now. The speed limit's test, a 1 MHz processor running a quarter
of its instructions under both processors, ran its first two slices'
and none after, its owed time left unpaid as the run ended: a run now
pays it before it returns. The video filter's test failed on ARM64
alone, 3 levels off where Linux is 1, for the same pixels, from x = 4
on, where the dither matrix's columns repeat; with the undithering's
division worked out per row, not per pixel, it passes, why it differed
not traced. Every test passes on both processors there. The render
check's window, asked for at 960 pixels square, was kept to 645 by the
Mac's screen: the check now expects the picture fitted to the window's
real size. CI's whole macOS job passes now, the tests and the render
check on ARM64 and the tests and the benchmark under Rosetta 2. E35: an AArch64 JIT (XL). E35
done ([jit.md](common/x86/jit.md#on-aarch64)): the dispatch, links,
returns and faults in A64, with the moves, the ALU (its x86 flags
worked out from the operands), IMUL, SETcc and the jumps made, every
other kind its handler called; Linux, and macOS with `MAP_JIT`'s write
protection; tested under qemu and on CI's ARM64 Linux. The x87 unit's
made kinds are made there too, and SIMD's moves, logic and MMX in
NEON; SSE's arithmetic stays with its handlers (an Arm processor's NaNs
and its flush to zero aren't SSE's). E36: guest threads run in parallel
(deferred: games of the time mostly use one). E37: Unicode windows and
text (L). E37 done
([windows.md](common/x86/windows.md#unicode-windows)), behind
`useUnicodeWindows()`: a window's form is its procedure's, and text and
characters are turned between the forms as they're sent, posted,
dispatched and called through `CallWindowProc`; a UTF-16 title is kept
whole beside its code page 1252 form, and `TextOutW`, `ExtTextOutW` and
`GetTextExtentPoint32W` draw and measure all of their text in the
TrueType fonts. `DrawTextW`, and text in messages beyond the title's,
stay in code page 1252.

Settings: `cpu`, `cpu_mhz`, `windows_version`, `memory`, `graphics_card`, `card_video_filter`; `program` and
`arguments` for records; `program_faults` and `exact_simd` for developers.

Sources: Intel's SDM; AMD's 3DNow! technology manual; Microsoft's Win32
documentation, the PE/COFF specification and its open specifications.

### F. XP-era games: graphics, sound, films and installers

By how often games of 2001 to 2005 need each *(guessed, to be counted with
the scan on owned discs)*: DirectSound 8 with 3D and EAX 2 (most often
through Miles or FMOD, which run as the game's own code); Direct3D 8, then
9 (most games from 2003); DirectInput 8; Bink through the game's own
`binkw32.dll`; InstallShield 5 to 12 and Windows Installer setups with
Microsoft cabinets; MPEG-1 and WMV films through DirectShow; then EAX 3
and 4, OpenAL, DirectSound's effects, DirectMusic 8 and other codecs.

Direct3D keeps one core: Direct3D 9 is built on Direct3D 8's device, as 8
is on 7's. One shader decoder for shader models 1 to 3 feeds the
processor's interpreter (the reference), the compute kernel (1.x only),
and a translator to SPIR-V and Metal for a new back end on the GPU's own
pipeline. D3DX is never stood in for: it's linked into the game, or comes
from the game's own DirectX installer.

**Phase 1.**

| Item | What | Effort |
|---|---|---|
| F1 | An "XP-era PC": `MediaLibraries::Machine` switches for Direct3D 8, DirectInput 8 and DirectSound 8, off by default, and a preset turning them on with DirectShow, DirectMusic and the larger mode list; `reluva-tool media-needs` checks with them, and knows `dinput8.dll`. Done (`Machine::directX8`, one switch for the three), but for the preset, which waits for a host to use it | S |
| F2 | Direct3D 8's gaps: swap chains and `ProcessVertices`, which end the run, and clip planes, which are taken but don't clip; its modes are [B3](#b-higher-resolution-and-anti-aliasing)'s (done), its video memory [C7](#c-choosing-the-graphics-api-and-the-voodoo-look)'s. Done ([directx.md](common/x86/directx.md#additional-swap-chains)): additional swap chains in windows, their interface defined at the first; `ProcessVertices` by the fixed function and by vertex shaders, with `DONOTCOPYDATA`; six user clip planes behind `Machine::userClipPlanes`, in the world or in clip space, clipping triangles, lines and points. Left out: full-screen swap chains and chains of a full-screen device, a chain's depth buffer, texture coordinates generated or transformed by `ProcessVertices`, its clip codes, clip planes in state blocks, the curved surfaces, and any host turning the switch on | M |
| F3 | Vertex blending (skinning) in Direct3D 7 and 8's fixed function. Done ([directx.md](common/x86/directx.md#vertex-blending)), behind `Machine::vertexBlending`: the caps, one to three weights between four world matrices, `0WEIGHTS`, Direct3D 8's 256 matrices by index and its declarations' blend weights and indices, normals blended and lit. Left out: `TWEENING`, `LASTBETA_D3DCOLOR` (Direct3D 9's), points scaled by the blended distance, and any host turning it on | S |
| F4 | DirectSound 8's missing answers: device IDs, speaker set-up, more channels, float and 24-bit buffers. Done ([dsound.md](common/x86/dsound.md)): `GetDeviceID`, the card listed and made by its own GUID, the speakers kept and read back, buffers of 24 and 32 bits, floating point and up to 8 channels, mixed to stereo by Reluva's own downmix. Left out: the speakers set change nothing heard, as the card stays stereo, and `GetCaps` says 8 and 16 bits still | S |
| F5 | ACM's MPEG Layer-3 decoder, the wave mapper through ACM, MP3 in WAV and AVI. Done ([acm.md](common/x86/acm.md), [wave-out.md](common/x86/wave-out.md), [mp3.md](common/audio/mp3.md)), behind `Machine::mp3Codec` and `Machine::waveMapper`: a decode-only MPEG Layer-3 driver, its tag and formats, MP3 streams decoded across buffers as they would be whole; the mapper playing ADPCM and MP3; WAVE files and films with MP3 sound heard through PlaySound, MCI, MCIWnd and DirectShow. Left out: encoding MP3, resampling or changing channels in the same stream as decoding, free-format MP3 in a stream, 16-bit programs (Windows 3.1 had no codec), and any host turning them on | S |

**Phase 2.** F6: a benchmark of the Direct3D back ends, before choosing
one (S). F7: fast A8R8G8B8 and 15-bit render targets on the processor and
the kernel, as X8R8G8B8 and 5:6:5 have already (M). F8: pixel shaders 1.x, `BLENDOP` and cube maps in the
compute kernel (L). F9: volume textures (M). F10: Microsoft cabinets
(MSZIP, LZX) and compressed `.x` files (M). F11: InstallShield cabinets 5,
6 and 8 to 12 (M). F12: disc images of the time (CloneCD, MDS, NRG, raw
BIN, cue sheets with WAVE tracks, UDF) as sources for the shared file
layer (M). F13: DirectInput 8's action mapping (M). F14: a check that
Miles, FMOD, Creative's OpenAL router and `binkw32.dll` run on emulated
DirectSound (S).

**Phase 3.** F15: Direct3D 9, first stage: `d3d9.dll` on the Direct3D 8
core, fixed function and shader model 1.x, a DirectX 8-class card (L).
F16: D3DX9 from the game's own DirectX installer, behind a setting off
until maintainers decide (S). F17: Windows Installer packages, on a
compound-file reader (L). F18: DirectShow on for XP-era games, with MPEG-1
system and video streams, MP2 sound and MCI's `mpegvideo` (L). F19:
`amstream.dll` (M). F20: DirectSound 8's effects, I3DL2 reverb first,
from their documented parameters (M). F21: `EAX.DLL` and EAX 3 and 4,
their identifiers found by watching games call them (M).

**Phase 4: the GPU's own pipeline.** F22: a GPU raster back end for
Direct3D 8 and 9, fixed function first (XL). F23: shader models 2.0 and
2.x: the decoder, the processor's reference, DirectX 9 caps (L). F24: the
translator to SPIR-V and Metal (L). F25: an OpenAL 1.1 stand-in with EAX 2
(L). F26: DirectShow graphs programs build themselves (L). F27: Video for
Windows codecs from the game's own files (M).

**Phase 5.** F28: shader model 3.0 (L). F29: ASF, WMV9 (VC-1) and the
player's own Windows Media decoders (XL). F30: MPEG-2 with AC-3 (L). F31:
DirectMusic 8 (L). F32: XInput 1.1 to 1.3 (S). F33: GSM 6.10 (S). F34:
LZMA and Inno Setup, then 7z, NSIS and bzip2 (L). F35: other AVI codecs:
Indeo 4 on the Indeo 5 code, Indeo 3, TrueMotion, MPEG-4 part 2 (L).

Settings: `directx_runtime`, `d3d_caps` (`dx7` to `dx9c`), `video_memory`,
`speakers`, `dsound_effects`, `eax`, `openal` (`game`, `reluva`, `off`),
`directshow`, `codec_drivers`, `xinput`; where Reluva draws is
[C](#c-choosing-the-graphics-api-and-the-voodoo-look)'s `drawing`.

Limits:

- This track is wasted without [E](#e-xp-era-games-the-processor-and-windows)'s
  SSE and speed work: most 2003 to 2005 programs, and middleware built
  for SSE, fault or crawl however complete Direct3D 9 is.
- Shader model 2 and later don't run usefully on the processor or the
  compute kernel; their speed needs F22 to F24.
- The GPU pipeline's pictures differ slightly between vendors, so its
  tests have tolerances; the software path stays the reference.
- DirectSound's effects and EAX's reverbs have their documented
  parameters and Reluva's own sound.
- WMV7 and 8, WMA, TrueSpeech, Quantum, MS-MPEG4, Indeo 3 and 4, and
  TrueMotion have no maker's specification; InstallShield's later
  cabinets, NRG, MDS and CCD are worked out from owned discs.

Sources: Microsoft's DirectX 8 and 9 SDK documentation; ISO/IEC 11172,
13818 and 14496-2; SMPTE 421M for VC-1; Microsoft's published ASF, CAB and
compound-file (MS-CFB) specifications; Creative's EFX guide for EAX's
meanings.

### G. Shared services, and other ideas

| Item | What | Effort |
|---|---|---|
| G1 | `GameOption` gets a slider range, an Advanced flag, a requirement (drawn off, with its reason) and tooltips per choice. Done ([launcher-integration.md](launcher-integration.md#options)): *Master Volume* is a slider; the machine's rows are under *Advanced*, each processor with its tooltip, and Jedi Knight's clock is drawn off without a processor profile. A game's own rows (`options`) have no sliders | S |
| G2 | One audio start for every engine (31 places start the mixer by hand now), with music, effects and speech volumes and surround for every game. Harbinger's rows of those names become the shared ones; Generations' keys of the same names (where its menu starts) are renamed first. Done ([the mixer](common/audio/mixer.md)): `audio::GameAudio` starts every engine's sound; *Music Volume*, *Speech Volume*, *Effects Volume* and *Surround* are every game's, the volumes a share of the game's own (`Mixer::setPlayerVolume` over `setTypeVolume`); Harbinger's rows and NFS's *Dolby Surround* are those; Generations' are `start_*`, moved once by `settings::moveOldKeys`. BotF's menu sound now takes the master volume too | M |
| G3 | A sweep of the docs that no longer match the code: `docs/common/x86/cpu.md`'s CMOV and FCOMI, the Windows 95 plan's Direct3D 8, and engines' pages that called finished work unfinished. Done | S |
| G4 | Frame pacing at VGA's 70.086 Hz and other rational rates, and "as the display"; adaptive vsync only where SDL accepts it, which its GPU renderer doesn't. Done ([presentation.md](common/graphics/presentation.md#the-frame-cap-and-vertical-sync)): `fps_limit` takes exact decimals (59.94, 70.086) and `display`; the pacer keeps to a grid; `vsync=adaptive`, falling back to vertical sync where refused | S |
| G5 | One MIDI device for every hosted API, and the player's choice of synthesizer: Reluva's General MIDI set, the OPL3, a SoundFont or DLS file (the `midi_instruments` key SimAnt offers now, for every game; Windows' own `gm.dls`, if the player has it), or a port. Done but the port ([general-midi.md](common/audio/general-midi.md)): `midi_synth` (Reluva's set, OPL3 FM, an instruments file, Windows' gm.dls on Windows) for every game with MIDI music (`GameplayCapabilities::midiSynth`: SimAnt, the windows engine; the DOS machine reads it too), played by the one synthesizer every hosted API uses, FM voices among its instruments. The port followed in G10 | M |
| G6 | Resampling quality, including interpolated DirectSound mixing (nearest-sample today, `src/emulation/x86/directx/dsound.cpp`). Done ([mixer.md](common/audio/mixer.md)): `resampling` (default, nearest, linear, cubic: Keys' cubic convolution) for the mixer's sounds, streams and queues and DirectSound's buffers, the default each as it was. Left out: the tracker's, the FM synthesizer's, ACM's and NFS's own resamplers, and a windowed-sinc choice | M |
| G7 | Picture adjustments on the processor's paths (the palette of 8-bit frames, the basic tier) and colour-vision filters. Done ([presentation.md](common/graphics/presentation.md#colour-vision-and-the-processors-adjustments)): `colour_vision` (corrected for, or shown as, protanopia, deuteranopia, tritanopia; Machado et al.'s matrices) in the post stage, and brightness, contrast and colour vision on the processor where there's no stage: 8-bit palettes and 32-bit 2D frames | M |
| G8 | Slow motion and fast-forward for hosted games, by a clock with a rate and SDL's audio frequency ratio. Done ([hosted-program.md](common/x86/hosted-program.md)): `game_speed` (25% to 400%) and the Slower and Faster shortcuts, for the windows engine: `RateClock` under the Win32 guest clock, `HostedProgram::setSpeed` with the frame cap scaled, `SDL_SetAudioStreamFrequencyRatio`. Left out: LEGO Island's, Alpha Team's and Jedi Knight's players, the DOS machine's clock, and sound at its own pitch | M |
| G9 | Recording the game's picture and sound to AVI, uncompressed, then MJPEG. Done ([recording.md](common/video/recording.md)): the Record shortcut (`shortcut_record`), `recording_format` (Motion JPEG or uncompressed) and `recording_fps`, for every game on the SDL system: the game's own picture at its size, the sound as heard, at the Game Speed's clock, coded on the recorder's own thread by Reluva's baseline JPEG encoder. Left out: the window as shown, OpenDML's large files (a new file each 1 GiB instead) | M |
| G10 | MIDI passthrough to the host's devices and synthesizers (ALSA, CoreMIDI, WinMM), for players with a real MT-32 or SC-55. Done ([midi-port.md](common/audio/midi-port.md)): `midi_synth` `port` and `midi_port`, for every hosted API but DirectMusic, sent at each message's time by the one synthesizer; ALSA's sequencer (loaded at run time), CoreMIDI and WinMM. Not yet played on a device | M |
| G11 | Sound-card profiles and a "vintage" output character. Done: *Sound Card* (`sound_card`) for the hosted Windows games' DirectSound, a Sound Blaster 16, Live! or Aureal Vortex 2 ([dsound.md](common/x86/dsound.md#the-card)), by what it mixes and places itself and its EAX or A3D; and *Vintage Sound* (`sound_character`) for every engine's mix, like a Sound Blaster 2.0, Pro or 16 ([vintage.md](common/audio/vintage.md)), its numbers guessed. Not in the dos engine's card choice, and not tried in a game | S |
| G12 | Internet play for hosted DirectPlay games through the meeting server. Done: DirectPlay's sessions listed at and joined through the meeting server, on the same socket as the local network, with Jedi Knight's `meetingserver` setting and `-meet` ([dplay.md](common/x86/dplay.md#through-a-meeting-server)); no host migration through it, and not yet tried in the game between two networks | M |
| G13 | A small file layer for drives backed by disc images, used by Windows' drives, MSCDEX and F12. Done: `DiscDrive` lays a disc's files out at their sizes and reads each off its image when first opened ([disc-drive.md](common/disc-drive.md)), for Windows' drives (the `windows` engine's D:, `-disc`) and DOS's CD drives given only an image; F12's formats will be more images for it. A file is read whole, not in pieces, and the layout isn't kept between runs | L |
| G14 | One import path, with every installer and image as an archive, before F10, F11, F17 and F34. Done: `openInstallArchive` opens a folder, a .zip, a disc's image, an InstallShield cabinet or .Z, a Wise or Setup Factory installer or a COMPRESS.EXE file as an `InstallArchive`, and `ImportPlan::add` takes files from one ([install-archives.md](common/install-archives.md)); `reluva-tool archive` lists them. Jedi Knight's import uses it; the other engines' are to move to it as they're next changed | M |
| G15 | A benchmark of the emulator's speed on each platform. Done ([benchmark.md](common/benchmark.md)): `reluva-tool x86-bench` times the x86 processor's loops (the cache's and the JIT's), the 16-bit processor's in real mode and an OPL3's sound, with `-json`; CI runs it on Linux x86-64, Linux ARM64, Windows and (when asked) macOS, a table in each job's summary. No record kept across runs, and no graphics timed | S |
| G16 | An MT-32 to General MIDI map, from Roland's MT-32 Sound List. Done ([mt32-map.md](common/audio/mt32-map.md)): `midi_map` `mt32` (*Music Written For*) maps the 128 preset timbres' program changes to General MIDI's, on every synthesizer. The Sound List has no chart of the rhythm part's keys, so they play as sent; a game's own timbres aren't followed | S |
| G17 | Binaural 3D sound on headphones for DirectSound 3D and A3D, from a model, as no measured set's licence is confirmed. Done ([binaural.md](common/audio/binaural.md)): `sound_3d` `headphones` (*3D Sound For*) places DirectSound's 3D buffers and A3D's placed sources by Brown and Duda's spherical head, each ear's delay and head shadow, in every hosted engine. No pinna, so nothing tells above from below, and only DirectSound's rear muffling tells ahead from behind; not tried in a game | M |
| G18 | A draft tool for Windows games, for a developer, as reluva-tool's `dos draft` is for DOS: a Windows game Reluva doesn't list, with E13's scan as its verdict and E15's record drafted ([D17](engines/dos/drafting.md)); no launcher panel, as [Decisions](#decisions) has it. Done ([drafting.md](engines/windows/drafting.md)): `reluva-tool windows draft` lists and scans the programs, chooses the game's, drafts its `GameRecord` (signatures, parts, processor), its metadata and a report, and runs it a while. Parts the scan can't see (`kPalettized`) are left for a developer | S |

Set aside, with why:

- **Save states for hosted games.** Their threads are host threads stopped
  inside Reluva's stand-ins, whose C++ state can't be saved. Continue Game
  and the games' own saves stay the answer. Rewind and rollback network
  play fall with it.
- **Achievements, and reading game text aloud**: not Reluva's to add
  across engines.
- **Loading libretro or ReShade shader presets, or building in DOSBox,
  86Box, Munt or Wine**: their code can't be used
  ([CONTRIBUTING.md](../CONTRIBUTING.md#not-allowed)).

### Shared rules

What the review of the designs found that no single track owns:

- **One register of setting keys**: each key's name, values and levels,
  in `src/common/settings.h`, and a test that fails when two launcher
  rows use one key with different values. Keys already stored keep their
  names and values: `renderscale`, `antialiasing` (Sith reads it with
  `atoi`, so `msaa4` would turn its multisampling off), `texturefilter`,
  `renderer`, `drawing`, `glideboard`, `music_volume`, `effects_volume`,
  `speech_volume`, NFS's `surround` and SimAnt's `midi_instruments`.
  Renames go through library maintenance once, at every level (`smooth`
  to `pixels`, Sith's `drawing=software` to `processor`).
- **One owner each**: the presentation stage (A3); the overlay's contract
  (B2); launcher rows (G1); shortcuts and the toast (A5); GPU picture
  adjustments (A6); shader builds (A2); Glide's overrides (C2); the
  compatibility scan (E13); the MIDI device (G5); the network links moved
  out of NFS (D20); disc images (G13); archives (G14); XInput (F32); the
  machine's profile (E15's records, which the other presets fill).
- **The order of colour**, written down once: the engine's own gamma, then
  DirectX's or Glide's gamma ramp, then the card's look (C1, C6, C9), then
  brightness, contrast and colour vision, then the CRT filter's gamma.
  Nothing is applied twice.
- **One GPU memory budget** across the presenter's targets, render scale
  times samples, the compute rasterizer's scaled copies and Glide's scaled
  renderer, with device loss handled.
- **Direct3D 12 on Windows.** The GPU device takes Vulkan or Metal shaders
  only, so a Windows PC without Vulkan has no 3D, no post stage and no
  compute rasterizer, and CI's Windows job has no Vulkan driver, so none
  of this is tested there. DXIL shaders (with DXC in the toolchain) are a
  track of their own.
- **Checks**: render checks for the presenter's frames (the testbed's
  8-bit pattern, RGBA frames), a scheduled Metal run (it's started by hand
  now), and a frame-time gate for the post passes on a low-end GPU.

### Order

```text
quick wins ─┬─ A1 ── A3 presenter ─┬─ A6 post stage ─┬─ A9 CRT ── A12 profiles
            │                      │                 └─ A11 ── C9 approximate look
            │                      └─ B1, B4 ── B5 render scale (Renderer3D) ── B13 post AA
            ├─ B2, B3 ── B6 ── B7 compute supersampling ── B8 hosted detail
            ├─ C1, C2, C3, C4 (after E13), B1 ── C5 API choice ── C7 card profiles
            ├─ E1, E2, E6 ── E12 ── E14 ── E15 generic host ── E17 SSE ── E32 first XP-era game
            │                                                     └─ F15 Direct3D 9 ── F22 GPU pipeline
            ├─ F1 ── F2 ── F8
            ├─ D1 ── D3, D4, D5, D6 ── D7 first DOS game ── D8, D9 sound ── D21 real mode
            └─ G1, G13, G14 (before the Graphics page, DOS CDs and installers)
```

The picture (A) comes first: every game gains from it, DOS games need its
aspect correction, and B, C and the filters build on it. Machine identity
(E phase 1) and the XP-era PC (F1) are cheap and unblock the generic host,
which every later XP-era game uses. DOS starts with D1, which changes
nothing for any game.

### Risks

- **Nothing to check against.** Most XP-era and DOS work has no game in
  Reluva yet. Each track's first game is chosen before its phase starts,
  and its pages stay *published* until one runs.
- **Duplicated work.** About twenty items were first planned twice under
  other names; [Shared rules](#shared-rules) names one owner for each.
- **Policy.** Several items wait on maintainers' decisions
  ([Decisions](#decisions)).
- **The test suite's time.** New systems get suites of their own, as
  `tests/common/windows.cpp` is large already.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Extend to DOS, and to Windows games up to about 2005 (DirectX 8 and 9) | The Windows 95 plan stopped at DirectX 7 and left DOS out; Direct3D 8 is already there, and most of what DOS needs is devices and services, not a new processor |
| December 2026 | DOS through a DOS extender's services answered by Reluva first, real mode second, no whole-PC emulation | It gets the 1994 to 1997 games running soonest, on the 32-bit processor's JIT; real mode reuses its devices; a whole PC costs most for the fewest games |
| December 2026 | One presentation stage on SDL 3.4's custom fragment shaders, with a basic tier for other renderers | It needs no second GPU device and keeps the launcher out of the filters; a CPU filter was too slow, and filtering inside the 3D renderer would miss 2D and hosted frames |
| December 2026 | Render scale for hosted Direct3D inside the compute rasterizer, not by replaying scenes as Jedi Knight's engine does | It works for games that read back; the replay keeps its place in Sith |
| December 2026 | Keep the setting keys already stored | Changing their values breaks players' settings and engines' parsing |
| December 2026 | The game chooses its renderer; Reluva presents a machine and, where needed, writes the game's own setting | A game knows only what its PC has; forcing a renderer it doesn't expect stops it |
| December 2026 | Card profiles only from documents or owned cards' caps | Plausible-looking caps would be guesses presented as facts |
| December 2026 | XP-era games through a generic host with a record per game, not "run any EXE" for players | Each game is still detected, documented and tested, as the launcher checklist asks |
| December 2026 | No save states for hosted games | Their state is spread across host threads and Reluva's stand-ins, and can't be saved reliably |
| December 2026 | MT-32 by a map to General MIDI and passthrough to the player's own device; no synthesis of its own | There's no public description of its synthesis, and Munt's code can't be used |
| December 2026 | D3DX never stood in for | It's large, the game ships it, and it runs as the game's own code |
| December 2026 | Programs Reluva doesn't list are a developer's tool only, never offered to players (D17, E15, G18) | Every game players see is detected, documented and tested; a tool that drafts a record is the start of adding one |
| December 2026 | The CP437 fonts from GNU Unifont, with Reluva's own box-drawing, shade and block characters | Unifont covers every character legibly under a licence Reluva can take; drawn lines are what must join across cells |

### Waiting for a decision

- Running Microsoft's redistributables from the player's own disc:
  `d3dx9_*.dll`, `msvcp80.dll`, Windows Media's decoders.
- Taking in permissively licensed code: pl_mpeg (MIT), MojoShader (zlib),
  the LZMA SDK (public domain).
- Reading Inno Setup's source as documentation of its format, and
  FFmpeg's as a reference for codecs with no specification, as for
  [Indeo 5](common/video/indeo5.md).
- The ASF specification's licence, and the VC-1 and MPEG patents.
- Naming a preset after a product ("Trinitron" is a trademark).

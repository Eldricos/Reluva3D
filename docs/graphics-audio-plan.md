# Windows 95 and 98 graphics and audio: plan

## Goal

A game of the Windows 95 and 98 years, run by its own program in the
[x86 emulator](common/x86/README.md), finds the graphics and sound
libraries it was written for, whichever of them it chose. "Done" is:

- **DirectX 1 to 7**: every graphics and sound interface of each version
  answers, and each method either works or returns a documented result.
  None ends the run.
- **Glide 2 and 3** in full, and the earlier Glide of the first Voodoo
  games.
- **OpenGL 1.1**, and the cut-down OpenGL drivers games shipped.
- **Windows' own**: WinG, WINMM's MIDI, mixer and wave functions, and the
  Audio Compression Manager.
- **3D sound**: DirectSound 3D with EAX 1 and 2, and A3D 1 to 3.
- **The card makers' own 3D libraries**, each only where a game needs it
  and a source [CONTRIBUTING.md](../CONTRIBUTING.md) allows describes it.

The years covered are 1995 to 1999, by a library's release. DirectX 8
(2000), OpenAL, EAX 3 and later, and Voodoo 4 and 5 are outside them. So
are DOS programs' libraries (`glide2x.ovl`, VESA), as the emulator runs
32-bit Windows code. DirectX 8 and 9, OpenAL, EAX 3 and 4, and DOS are
planned in [expansion-plan.md](expansion-plan.md). Direct3D 8,
DirectInput 8 and DirectSound 8 have stand-ins already
([directx.md](common/x86/directx.md#direct3d-8),
[dsound.md](common/x86/dsound.md)), off unless an engine turns them on
(`MediaLibraries::Machine::directX8`). None does yet.

This is about games hosted in the emulator. Engines rewritten from
scratch draw through `src/graphics/gfx3d.h` and play through `src/audio/`,
and need none of it.

### What there is

Read from the source in December 2026, the phases that are done included. "Ends the run" is what
the COM host does when a method isn't stood in for
(`src/emulation/x86/com.cpp`).

| System | There now | Missing |
|---|---|---|
| DirectDraw 1, 2, 4, 7 | Objects, surfaces, flips, blits, palettes, gamma, clip lists, private data | Overlays (refused, as by a card without them) and YUV formats |
| Direct3D 1 and 2 (DirectX 3, 5) | Execute buffers, devices (the Ramp one too, and 8-bit modes, for the games that want them), viewports, materials, lights, textures, picking | Dithering into 8 bits |
| Direct3D 3 (DirectX 6) | `IDirect3D3`, its device, viewports, materials and vertex buffers | Background depth surfaces aren't copied in |
| Direct3D 7 | Transforms, lighting, 8 texture stages, fog, blending, vertex buffers, clip planes | `GetInfo` has no figures, as outside DirectX's debugging version |
| The rasterizer, for all of them | Software and GPU; RGB, palettized, luminance, compressed and bump textures; stencil | Anisotropic filtering, 4-bit palettized textures |
| Direct3D Retained Mode | Frames and their motion, devices, viewports, lights, meshes, mesh builders, textures, wraps, picking, animations, `.x` files, shadows, user visuals, interpolators | Progressive meshes (their files aren't documented) |
| Glide 2 (`glide2x.dll`) | Drawing, textures, the utility library, five boards | `ConvertAndDownloadRle` and `guTexCreateColorMipMap`, which no document explains, and `grSplash` do nothing |
| Glide 3 (`glide3x.dll`) | The same, with Glide 3's own | `grSplash` does nothing; the later extensions |
| Glide before `glide2x.dll` (`glide.dll`) | Glide 2.1 | `grSstVRetraceTicks`, and `sst1init.dll`, which no document describes |
| OpenGL | OpenGL 1.1 and its era's extensions, `wgl`, GLU, GDI's pixel formats, the MiniGLs by name | NURBS, colour-index windows |
| WinG, DCI | [WinG](common/x86/wing.md) for 32-bit programs; [DCI](common/x86/dciman.md)'s primary surface | DCI's offscreen and overlay surfaces |
| **Card makers' libraries** | Glide only | [Waiting for a game](#9-wing-dci-and-the-card-makers-libraries-done): S3's S3D and MeTaL, Rendition's Speedy3D and RRedline, PowerSGL, ATI's 3D CIF, Matrox's MSI, Creative's CGL, NVIDIA's for the NV1 |
| DirectSound | Playback, notifications, writing the primary buffer, 3D buffers and listener | PCM only |
| **EAX** | EAX 2; EAX 1's environments | EAX 1's property sets |
| **DirectMusic** | A player of its files, a DLS synthesizer, and [its objects](common/x86/directmusic.md) up to DirectX 7 | A program's own tools and tracks, chordmaps' chords |
| A3D | [A3D 1 to 3](common/x86/a3d.md), with occlusion and reflections | Reverb; reflections a program places itself |
| WINMM wave out | All of it for 8 and 16-bit PCM | Wave in, which has no device |
| WINMM MIDI | `midiOut` and `midiStream`, on a synthesizer with instruments of Reluva's own | MIDI in, which has no device |
| WINMM, the rest | MCI's CD, wave, MIDI and movie devices, by message and in words, `PlaySound`, the mixer functions, joysticks, `mmio` | Nothing known |
| Audio Compression Manager | PCM, Microsoft and IMA ADPCM, both ways | Other codecs, filters, a program's own drivers |
| **Video for Windows** | [MCIWnd](common/x86/mciwnd.md); [its codecs and `DrawDib`](common/x86/video-compression.md), for decoding; [AVI files' streams](common/x86/avi-file.md), read | Compressing and writing films; Indeo 3 and 4 |
| DirectShow (ActiveMovie) | [Films and sound files played](common/x86/directshow.md) through its filter graph | MPEG films, a program's own filters, `amstream.dll` |

Miles, Smacker, Bink, QMixer and the like need no work of their own: they
ship with their games and run in the emulator, on the systems above.

## Phases

Each phase is a pull request or more of its own, one topic each
([COMMIT_STANDARD.md](COMMIT_STANDARD.md#pull-requests)). Each ends with:

- suites in `tests/common/` that call the interface as a program would,
  with data made in the test, and are listed in the root `CMakeLists.txt`;
- its page in `docs/common/`, new or changed, saying what is supported,
  what isn't, and the source and confidence of each fact;
- the tests, style tools and docs checks of
  [AGENTS.md](../AGENTS.md#before-you-finish) passing;
- the games already hosted drawing and sounding as before: their
  records unchanged, or each change explained.

### 1. Groundwork (done)

- **What games need.** `reluva-tool media-needs` goes through a game's
  folder and names the libraries each program imports or loads by name,
  the COM interfaces whose IDs it holds, and which of those are missing.
  Run on the games to hand, its list decides the order of phases 7 and 9.
- **No surprises.** `common.unit.media_libraries` calls each method of each
  interface, and lists those that end the run. The list only gets shorter.
- **One way to add them all.** `x86::MediaLibraries` gives a process every
  library here, and the hosted games start through it (`nfs` keeps a
  DirectX of its own).

[media-libraries.md](common/x86/media-libraries.md) has the details.

### 2. DirectX 6, and the rasterizer's gaps (done)

The one DirectX version missing, and what it brought
([directx.md](common/x86/directx.md)). The games already hosted are kept
to the texture formats they were checked with (`DirectX::formats`), until
each is played with the rest.

- Direct3D 3's interfaces, on the Direct3D 7 device as Direct3D 2's are:
  its device, viewport, material, lights and vertex buffers.
- Stencil buffers: the formats, clears, tests and operations.
- DXT1 to DXT5 textures, palettized and luminance textures, bump mapping.
- Each in the software rasterizer first, then the same in the GPU's, and
  the two compared in the tests.

Done when: a test program draws a stencilled, multitextured, compressed
scene through Direct3D 3, the same in software and, within a rounding step,
on the GPU.

### 3. The rest of DirectDraw and Direct3D 1 to 7 (done)

- Done: every DirectDraw and Direct3D method on phase 1's list
  ([directx.md](common/x86/directx.md)).
- Overlays with YUY2 and UYVY, once a game needs them: a program has to do
  without on a card with none, so they're refused for now.
- Done: the Ramp device, drawing into 8-bit surfaces, and 8-bit display
  modes for the engines that ask for them.
- Done: every Retained Mode method
  ([d3drm.md](common/x86/d3drm.md)), though a progressive mesh stays
  empty: what its files hold isn't documented.

- Done: DirectInput's object lists and force feedback's answers, and the
  A3D methods left.

Done when: phase 1's list is empty for DirectDraw and Direct3D. It's empty
for every interface.

### 4. DirectSound in full, and EAX (EAX 1's property sets left)

- EAX 2 is done ([dsound.md](common/x86/dsound.md)). EAX 1 waits for its
  property sets' identifiers: its documentation leaves them to its own
  `eax.h`, and version 2.0's doesn't have them. A game that asks for them
  has their GUIDs logged. Its reverb mix goes with them.
- Only Need for Speed III's engine offers a card with hardware buffers,
  without which games don't use EAX, and that game doesn't ask for it. The
  others are each to be tried with their own game.
- Need for Speed III and II SE are on it too.

Done when: a test streams by notifications, and hears a source reverberate
by its EAX environment.

### 5. MIDI, and the rest of WINMM (done)

- **A MIDI device**: `midiOut` and `midiStream` on the DLS synthesizer
  ([dls.md](common/audio/dls.md)).
- **Instruments of Reluva's own**: a General MIDI set, its 128
  instruments and drums generated by code from waveforms and envelopes
  written here, with no recording from anyone else's set. A player who has
  Windows' `gm.dls` can choose it instead, for the sound the games had.
- MCI's sequencer, wave and movie devices, `mciSendStringA` and
  `MCI_NOTIFY`; `PlaySound`.
- The mixer functions, on the game's own volumes, never the computer's.
- What wave out lacks; wave in, as a machine with none.
- The Audio Compression Manager: PCM conversion, Microsoft and IMA ADPCM,
  then others as games need them.
- No engine gives its game a MIDI device yet: each is to be tried with its
  own game, as is the choice of `gm.dls`, which only `reluva-tool
  midi-render` offers.

Done when: a test plays a MIDI stream it made on Reluva's own instruments,
hears its notes, and gets its callbacks on time.

### 6. OpenGL (done)

- `opengl32.dll`: OpenGL 1.1's functions and `wgl`'s, GDI's pixel format
  functions, and `glu32.dll`'s.
- The extensions games of the time looked for, multitexture first.
- Drawn by the DirectX rasterizer's pixel code, software and GPU
  ([opengl.md](common/x86/opengl.md)).
- The MiniGLs (3dfx's and others') are this library under another name,
  for a machine said to have a Voodoo.
- Left out: `GL_SGIS_multitexture`, which drivers had by a draft with no
  published document; NURBS; colour-index windows. No game has been tried
  on any of it yet.

Done when: a test program draws a lit, textured, blended scene with lists
and vertex arrays, in software and on the GPU.

### 7. The rest of Glide (done)

- `glide.dll`: Glide 2.1, on the same board as Glide 2's
  ([glide.md](common/graphics/glide.md#glide-21)).
- Glide offered to any hosted game, by the board its PC has
  (`x86::MediaLibraries::Machine::voodoo`).
- Left out: `sst1init.dll`, and what `ConvertAndDownloadRle` and
  `guTexCreateColorMipMap` do, for want of a document; the later
  extensions, until a game is found that uses one. No game has been tried
  on `glide.dll` yet.

Done when: a test draws through `glide.dll`, and Glide has no stubs but
the splash screen and the functions no document explains.

### 8. DirectMusic, A3D and films (done)

- DirectMusic's COM objects (DirectX 6.1 and 7) over the player there is
  ([directmusic.md](common/x86/directmusic.md)): loader, performance,
  segments, ports, and plain MIDI files (done; no game has been tried on
  them yet).
- A3D 3's pitch, Doppler shift, cones, occlusion and reflections heard;
  A3D 2's objects; and A3D 1, an extension of DirectSound
  ([a3d.md](common/x86/a3d.md); done, and not yet listened to in a game).
- DirectShow's filter graph for playing a file: its films and sound
  through Reluva's own decoders ([directshow.md](common/x86/directshow.md);
  done, but for MPEG films; no game has been tried on it yet).

Done when: a test plays a segment through DirectMusic, and a source heard
through A3D 1 and 2 as through 3.

### 9. WinG, DCI and the card makers' libraries (done)

- WinG ([wing.md](common/x86/wing.md)), on the GDI there is, and DCI
  ([dciman.md](common/x86/dciman.md)), on DirectDraw (done; no game has
  been tried on them yet).
- Each card maker's library comes one at a time, only when a game that
  Reluva is to run needs it, has no other renderer as good, and an
  allowed source describes it. No game in Reluva, or planned for it, is
  known to need one, so none is in. What was found to work from, by a
  search in December 2026:

  | Library | A source to work from |
  |---|---|
  | S3's S3D | Its Toolkit's SDK 2.6 is said to be in public copies, unopened: whose they are, and on what terms, is to be checked first |
  | PowerVR's PowerSGL | None found |
  | ATI's 3D CIF | An SDK is said to be public, unopened |
  | Rendition's RRedline | Rendition's own [programming guide](https://www2.vgamuseum.info/images/doc/rendition/pguide.pdf) |
  | Rendition's Speedy3D | None found but a mention of its SDK |
  | S3's MeTaL | None found |
  | Matrox's MSI | None found |
  | Creative's CGL, NVIDIA's for the NV1 | None found for CGL; the NV1's wasn't searched for |

Done when: WinG and DCI are tested, and each other library is either in or
has its reason here.

### 10. Video for Windows (done)

- The codecs of `msvfw32.dll` for programs that decode films' frames
  themselves, and the whole of `DrawDib`
  ([video-compression.md](common/x86/video-compression.md)) (done; no
  game has been tried on it yet).
- `avifil32.dll`: AVI files read by their streams, and frames got from
  them ([avi-file.md](common/x86/avi-file.md)) (done; no game has been
  tried on it yet).
- Writing films, by either, only if a game needs it.

Done when: a test reads a film and its sound through `avifil32.dll`, and
decodes it both by that and by the codecs.

### Order

```text
1 ─┬─ 2 ─┬─ 3
   │     └─ 6
   ├─ 4 ─── 8
   ├─ 5 ─── 8
   ├─ 7
   ├─ 9
   └─ 10
```

Phases 2 and 4 come first after the groundwork: DirectX 6 is the only
DirectX version missing, and DirectSound is what most games play through.
MIDI is next, as games with it have no music at all now.

### Risks

- **Few games to check against.** Most of this has no game in Reluva yet,
  so its confidence stays *published* until one runs. Phase 1's scan is to
  find games for it.
- **Newer programs need more than libraries.** The emulator has no SSE or
  3DNow! ([README.md](common/x86/README.md#what-reluva-supports)), and by
  default a program's own faults end the run rather than reaching its
  handlers ([exceptions.md](common/x86/exceptions.md#the-programs-own-faults)),
  as one testing for an instruction would. A game may stop there first.
- **The card makers' documents** may not be public, or not on terms
  Reluva can use. A library with none waits.
- **The test suite's time.** `tests/common/windows.cpp` is large already:
  new systems get suites of their own.

### Sources

| For | From |
|---|---|
| DirectX, WINMM, ACM, WinG, DCI, Video for Windows | Microsoft's SDK documentation and headers |
| OpenGL | The OpenGL 1.1 specification, and the extensions' registry |
| Glide | 3dfx's manuals and SDK headers ([glide.md](common/graphics/glide.md)); for `glide.dll`, 3dfx's pages at gamers.org. The licence of the 2.1.1 SDK forbids using it here |
| EAX | Creative's EAX 1.0 and 2.0 guides ([environments.md](common/audio/environments.md)) and 2.0's `eax.h`; 1.0's is still to be found |
| A3D | Aureal's [A3D 3.0 API Reference Guide](https://www.worknd.ru/a3d30ref.pdf), and the facts in the headers and guides of [its SDKs](https://github.com/sigmaco/a3d-sdk) |
| Card makers' libraries | Listed in [phase 9](#9-wing-dci-and-the-card-makers-libraries-done) |

No code or notes come from Wine, dgVoodoo, nGlide, Mesa or any other
implementation, nor from 3dfx's released Glide source.

DirectX's dates are Microsoft's:
[6.0, August 1998](https://news.microsoft.com/1998/08/07/microsoft-ships-final-release-of-directx-6-0/),
[7.0, September 1999](https://news.microsoft.com/1999/09/22/microsoft-ships-final-release-of-directx-7-0/).
A3D 1 as an extension of DirectSound, and 2 as an engine of its own, is
[Aureal's account of June 1999](https://combatsim.com/memb123/htm/june99/sound-api.htm).
EAX 1 (1998) and 2 (1999) are dated by
[Wikipedia](https://en.wikipedia.org/wiki/Environmental_Audio_Extensions).
The card makers' libraries, and `glide.dll` as the first games' Glide, are
from search summaries of [VOGONS](https://www.vogons.org/viewtopic.php?p=1086213)
threads that couldn't be opened, and are to be checked.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Stop at DirectX 7 | DirectX 8 came out in 2000, replaces DirectDraw and adds shaders: a project of its own |
| December 2026 | MIDI plays on a set of instruments Reluva makes itself, or on the player's own DLS file | Windows' `gm.dls` isn't ours to ship or copy from, but its layout and General MIDI's list are published, so a set of our own can fill the same place. It won't sound the same, so the player's file stays a choice. If our own set proves too poor, the player's file is the way |
| December 2026 | Card makers' libraries only as games need them, for now | Most games that used one also had Direct3D or Glide *(to be checked by phase 1's scan)*, and their documents are scarce |
| December 2026 | OpenGL drawn by the DirectX rasterizer's pixel code, not passed to the computer's own OpenGL | The same picture on every machine, testable without a GPU, and macOS's OpenGL is deprecated |

# Star Wars: Starfighter: the picture's size and shape

> **Status:** partial · **Code:** `src/engines/starfighter/host/picture.cpp` · **Checked against:** the retail program, English (US) 1.0, running in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

The game draws missions at any size it's told, but everything on them is
laid out for a 4:3 screen, and its menus are always 640 by 480. Reluva
offers larger pictures, wider ones and smoother ones by changing a few
places in the game's libraries as they're loaded.

Addresses are with each library at 0x10000000, where its file asks to go.

## How it works

### Sizes

- Missions are drawn at the registry's `DefaultWidth` and `DefaultHeight`
  ([running.md](running.md#the-registry)). Any size Direct3D lists will do;
  with another the game stops with a message.
- The Flash menus and the movies have a display mode of their own:
  `CD3DRenderer::StartUIMode` (`LECDirect3D.dll`, 0x1000c051) sets 640 by
  480, the numbers in the code at 0x1000c082 and 0x1000c089, and
  `EndUIMode` (0x1000c0fd) goes back. The menus' player scales itself to the
  mode's size over 640 by 480 (`Europa.exe`, 0x427d93), so they're sharp in
  a larger one.
- A movie's frame is copied to the back buffer's top left corner as large
  as it is (`BinkCopyToBuffer`, `LECDirect3D.dll`, 0x100012d6). Of the 19,
  17 are 640 by 448, and are shown with black below them.

### Views

A view (`CView`) has a place on a screen of 640 by 480, whatever the real
one's size, and at 0x78 and 0x7c its field of view across, in radians, and
its height over its width.

- `C3DEngine::RenderScenegraphs` (`LEC3DEngine.dll`, 0x1003dfc0) draws the
  world through a full screen view, 70 degrees across in flight. Before that
  it works out what's in sight, by `CFrustum::Setup` (0x1002a3b0), called at
  0x1003e22d and 0x1003e2d7.
- `RenderPanelOverlays` (0x1003e390) then draws the instruments, the sight,
  the marks on targets, the bars of scenes, fades, the briefing and the
  pause menu, each in a view of its own.
- `CD3DRenderer::SetView` (`LECDirect3D.dll`, 0x1000e3fa) makes a view's
  place the viewport, at 0x1000e536. On a wide screen it gives neither the
  whole screen nor 4:3: 1042 by 720 of 1280 by 720.
- The picture is cleared through the viewport of the view set last, which
  is an overlay's of the frame before.

### Time

- `CTaskManager::Execute` (`LECCore.dll`, 0x1002327a) measures how long
  each frame took by `QueryPerformanceCounter`, and moves the world on by
  that. A frame doesn't wait for anything, so a mission runs as fast as the
  computer can draw it: more than 30 frames a second needs nothing changed.
- A frame counts as 200 milliseconds at most (0x10022d90), so below 5
  frames a second the game slows down.
- `SetFrameRate` (0x100236ed) makes each frame count as one of so many a
  second, however long it took. Only a console command calls it.
- The menus go on in steps of 35 milliseconds
  ([running.md](running.md#drawing)).

## In Reluva

| Setting | What it does |
|---|---|
| *Resolution* | 640x480 to 1920x1440, as at 4:3. The menus are as tall as the missions |
| *Widescreen* | 16:9, 16:10 or 21:9 (64:27), as tall as at 4:3, and seeing more at the sides |
| *Anti-aliasing* | *2x2*: missions drawn twice as wide and twice as tall, each pixel shown the average of four |

`Picture` has the sizes, and changes each library as it's loaded, if the
code there is what's expected:

- **`StartUIMode`'s numbers** become the menus' size.
- **A movie's frame** is enlarged to that size before the back buffer is
  unlocked (0x100012e4).
- **`CFrustum::Setup`'s two calls** widen the world's view first: the
  tangent of half its field of view grows as the screen's shape does, and so
  what's in sight is worked out for the wider view.
- **`SetViewport`'s call** gives a view widened so the whole screen, and any
  other the 4:3 middle. The marks on targets fall in the right places, as the
  game works them out for 640 by 480 and the world is as tall as it was.
- **What covers the screen** reaches the sides by the emulator's Direct3D
  (`DirectX::fillSides`): clears, fades and the bars of scenes; the briefing's
  picture has black beside it.

Direct3D 8 here takes 4096 pixels across. *2x2* would need more for
1920x1440 in 16:9 or 21:9 and for 1440x1080 in 21:9, which are shown
without it.

The arrow towards a target out of sight stays at the edge of the 4:3
middle, also when the target can be seen beside it *(inferred, from where
it's drawn)*.

At most 60 frames a second are shown.

## Sources and checks

- **The code** read in a disassembly; the libraries export their
  functions' names. The places were found by tracing the calls to Direct3D
  8 in the emulator.
- **Three missions with each setting**, December 2026: missions `r01`,
  `n08` and `r23` begun, and flown for some seconds without steering, at 1280
  by 720, at 1280 by 960, and at 640 by 480 with *2x2*, by `reluva-tool
  starfighter host` on the processor. The pictures were looked at by eye:
  the briefings, scenes with bars, flight with its instruments and target
  marks, and the pause menu. Nobody has played with them.
- **Speed:** three of those at once on a 4-processor machine with no
  graphics card went at 4 to 10 frames a second in flight. Not measured on
  a graphics card.
- **Not looked at:** every kind of view the later missions may use, and
  whether something waits beside the 4:3 picture to be seen in the wider
  world, as a ship put out of sight.
- **Tests:** `starfighter.unit.picture`, on made-up libraries with the code
  that's changed; `common.unit.direct3d8` for the sides.

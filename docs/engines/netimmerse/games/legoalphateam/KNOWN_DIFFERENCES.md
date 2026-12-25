# LEGO Alpha Team: known differences from the original

Where Reluva is known to behave differently from the game running on a
Windows machine of its time. Each one is either deliberate, or a
consequence of how Reluva runs the game; none stops a mission being
played. Things that may differ but haven't been checked are in
[UNCONFIRMED.md](UNCONFIRMED.md).

Reluva runs the game's own program and DLLs unchanged
([systems/running.md](systems/running.md)). So the game's logic, physics,
camera, menus and saving are the original's own code. The differences are
in what Reluva supplies in place of Windows, DirectX, Aureal A3D and the
hardware.

## By choice

### Pictures

- **Drawn in software.** Direct3D 7 is a software rasterizer
  (`src/emulation/x86/directx/raster.cpp`) following the DirectX 7
  documentation's fixed-function pipeline, not a graphics card. A card of
  2000 drew with its own quirks, which ours doesn't copy:
  - no dithering in 16-bit colour: colours are rounded to the nearest
    5-6-5 value;
  - the mip level is chosen once per triangle, not per pixel;
  - bilinear filtering only (no card-specific trilinear or anisotropic
    filtering);
  - pixel centres at whole coordinates with a top-left fill rule, as the
    documentation has it.
- **Floating-point precision** is Direct3D's: the FPU is put in single
  precision when the device is made, as Direct3D 7 does without
  `DDSCL_FPUPRESERVE`. Found because at double precision the camera at
  Mission One's end framed the skull door wrongly. As on the processor, that
  precision rounds additions, subtractions, multiplications, divisions
  and square roots, not `sin`, `cos`, `tan` and the other transcendental
  instructions (Intel SDM vol. 1, 8.1.5.2), whose results are worked out
  by Reluva's own functions, the same on every system
  ([maths.md](../../../../common/maths.md)), in doubles, where the x87 has
  64 bits.
- **Gamma and brightness** are applied to each frame shown, in place of
  the display's gamma ramp.
- **Display modes:** the game's choice of resolution and colour depth
  (640x480 to 1024x768, 16 or 32 bits) is drawn at that size. Its
  *Screen Resolutions* setting in Reluva, set to more, offers it more
  than those six, widescreen sizes among them; untried in the game. The
  mode `Game.txt` keeps is offered too, whatever the setting, so the
  game can set it again at its start
  ([options](systems/options.md#in-reluva)). In exclusive fullscreen, a mode change takes the
  desktop's size, as DirectDraw does.

### Timing and speed

- **At most 60 frames a second.** The game draws as fast as it can and
  relies on `Flip` waiting for the display. Ours paces flips to a 60 Hz
  display whatever the real one runs at.
- **The processor's speed** as the game measures it
  (`DDCaps::CalcProcSpeed`, RDTSC across a `Sleep`) reads as the clock
  the *Processor* and *Processor Clock (MHz)* settings give, 1 GHz unless
  either is set ([options](systems/options.md#in-reluva)), so by default
  it recommends full detail (shadows, environment animation) where a
  period machine might not.

### Starting and leaving

- **The intro movie** (`lmiintro.avi`) only plays if it has been copied
  from the CD into the install folder (the installer leaves it on the
  CD). Without it, the launcher shows it as *Missing Content* in the
  game's details, with how to add it. A key or click skips it, as in the
  original; its very last frame isn't shown.
- **Quitting Reluva** while the game runs (closing the window, Ctrl+F5)
  asks first, and doesn't save: the game itself saves only through Exit
  Game and as an Adventure moves on, as it does on Windows.

## Bugs fixed

None, by design: Reluva runs the game's own program and DLLs unchanged
([systems/running.md](systems/running.md)), so the original's own bugs
are kept as they are. One shows in Reluva as it would on Windows:
`AutoLoadPuzzle` in `Config.txt` gives a black screen
([Not supported, and not needed](#not-supported-and-not-needed)).

## Not yet as the original

### Timing and speed

- **Slower than the original on its own hardware** in busy scenes. The
  game's code runs in an x86 emulator with native code generation (JIT)
  and the drawing is done on the processor: about 45 frames a second in
  missions at 1024x768x32 on a 2020s desktop, lower in wide camera shots
  with much on screen, and dips while the attract sequence loads its next
  level ([research/speed.md](research/speed.md)).

### Sound

Aureal A3D is stood in for (`src/emulation/x86/a3d.cpp`) from its public
SDK documentation, through Reluva's mixer:

- 3D sounds get a volume from their distance (A3D's inverse-distance
  model, with each source's minimum and maximum distance) and a stereo
  pan from their side of the listener.
- **Not heard:** its HRTF positioning (sounds behind you sound like sounds
  beside you), and occlusion and reflections. `IsFeatureAvailable` reports
  neither of these, so the game takes the paths it takes on a card without
  them; the stand-in has them ([a3d.md](../../../../common/x86/a3d.md)), and
  the game hasn't been tried with them.

### Not supported, and not needed

- A fault of the game's own code (memory out of bounds, division by zero)
  ends the run, even where the game would handle it. It hasn't been seen
  to need that.
- `AutoLoadPuzzle` in `Config.txt` (skip the menus straight to a
  mission) gives a black screen. That's the game's own code: the key is a
  leftover the shipped game doesn't support (traced in
  [systems/missions.md](systems/missions.md)).
- MMX and SSE instructions aren't emulated: the game's DLLs don't use them.

## Additions outside the game

- Reluva's data viewer, which the original doesn't have: a separate
  program, `reluva-viewer`, which the game doesn't open.

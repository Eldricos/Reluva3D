# The graphics, sound and input libraries

## What it is

`src/emulation/x86/media_libraries.{h,cpp}` gives a hosted program every
graphics, sound and input library there is a stand-in for, at once, as a
PC of the time would have had them. `src/emulation/x86/media_needs.{h,cpp}`
reads which of them a program needs before it's run.

## What Reluva supports

- **`x86::MediaLibraries`**: DirectDraw and Direct3D, Retained Mode,
  [OpenGL](opengl.md), [WinG](wing.md), [DCI](dciman.md),
  DirectSound, DirectInput, DirectPlay, WINMM's joysticks, CD audio and
  `waveOut`, [MCI](mci.md), [PlaySound](play-sound.md), the
  [mixer functions](mixer-device.md) and MCIWnd,
  [Video for Windows' codecs](video-compression.md) and
  [files](avi-file.md), the
  [Audio Compression Manager](acm.md);
  [MIDI output](midi-out.md), [DirectMusic](directmusic.md) and
  [DirectShow](directshow.md) where the host gives them a mixer. Aureal A3D is
  there only on a machine said to have it, as are 3dfx's
  [OpenGL drivers](opengl.md), DirectSound unless it's said not to: a program, or a sound
  library it came with, chooses between them by which it finds. So does
  [Glide](../graphics/glide.md): `Machine::voodoo` is the board, and with one
  there are `glide.dll`, `glide2x.dll` and `glide3x.dll`, drawn where
  `Machine::voodooDrawing` says (the processor unless a host asks for the
  GPU, [made at the first open](../graphics/glide.md#glide-in-a-hosted-program)).
- **An XP-era PC** (`Machine::directX8`): DirectX 8's
  [Direct3D](directx.md#direct3d-8) (`D3D8.dll`), DirectInput (`DINPUT8.dll`, and
  its class to `CoCreateInstance`) and DirectSound (`DirectSoundCreate8`,
  its classes and position notifications). They're off by default: their
  interfaces take room in the process's memory, and a program of the
  1990s run without them keeps the addresses its tests' records have.
  No host turns them on yet. Under a
  [Windows version](windows.md#the-system-under-a-version) the
  registry's DirectX key says 8.0 with them and 7.0 without.
- **Vertex blending** (`Machine::vertexBlending`): Direct3D 7's and 8's
  devices saying they blend world matrices, and blending by
  `VERTEXBLEND` ([directx.md](directx.md#vertex-blending)), as a card
  with transform and lighting in hardware has it. Off by default: a
  program that finds it may draw its models another way, and the tests'
  records keep theirs. No host turns it on yet.
- **User clip planes** (`Machine::userClipPlanes`): Direct3D 8's device
  saying it has six, and clipping by those `CLIPPLANEENABLE` turns on
  ([directx.md](directx.md#user-clip-planes)). Off by default, for the
  same reason. No host turns it on yet.
- **MP3 and the wave mapper** (`Machine::mp3Codec`, `Machine::waveMapper`):
  the MPEG Layer-3 decoder Windows 98 and later have, among the
  [Audio Compression Manager](acm.md)'s drivers, and with it WAVE files
  and films' sound in MP3 heard through [PlaySound](play-sound.md),
  [MCI](mci.md), MCIWnd and [DirectShow](directshow.md); and the wave
  mapper taking what the codecs decode ([waveOut](wave-out.md)). Two
  switches, as the mapper's conversion is older than MP3's codec (Windows
  95 had it, with ADPCM's *(guessed)*), and a game may want either alone. Both are off
  by default: a program that lists the drivers, or tries formats on the
  mapper, runs more of its code for more, and the tests' records keep
  theirs. No host turns them on yet.
- **More display modes** (`Machine::displayModes`): later monitors'
  sizes, widescreen among them, up to the desktop's
  (`DisplayModeChoice::desktop`), through `EnumDisplaySettings`,
  DirectDraw and Direct3D 8 alike
  ([display modes](windows.md#display-modes)). Off by default, for the
  tests' records; LEGO Alpha Team's host turns it on when the player
  asks.
- **`x86::MediaScanner`**, and `reluva-tool media-needs <folder>` with it:
  for each program and DLL in a folder,
  - the libraries it imports, and those it only names in its data, in 8-bit
    or 16-bit characters, as one loaded with `LoadLibrary` is;
  - each function imported that nothing stands in for, or that does nothing;
  - the COM interfaces and classes whose IDs it holds, and which of those
    are missing.

  It looks at 32-bit Windows programs. A packed or encrypted one shows only
  what its unpacker needs. [`windows-needs`](windows-needs.md) looks at
  every import, not only these libraries', and gives a verdict. An ID may be there because a library was linked
  in whole, so one that's missing isn't always one that's used.

## How it works

The scanner makes a process of its own with every library and asks it, so
its answers follow what's there with no list to keep: a function by
whether it's provided, an interface by what `ComHost::define` has recorded
(`Win32Process::comInterfaces`), a class by making one. Only the names of
what's worth reporting are a list of its own.

All of them together are more functions than a processor has room for
unless it's asked for more (`Cpu`'s `maxNatives`), as the scanner does. No
one PC had them all; a host that gives its game more than fit is warned
of each that doesn't.

What a host provides after making its `MediaLibraries` stands in place of
theirs, as the last stand-in for a function is the one that's called.

## Sources and checks

- The interfaces' and classes' IDs are those of Microsoft's headers in the
  Windows SDK (`ddraw.h`, `d3d.h`, `d3d8.h`, `dsound.h`, `dinput.h`,
  `dmusicc.h`, `strmif.h`, `amstream.h`), checked against its version
  10.0.22621, and the DirectX 8.0 SDK's `dmusici.h`. DirectX 8's are the
  ones its own stand-ins define.
- `common.unit.media_libraries` calls every method of every interface, and
  has the list of those that would end a program's run, which only gets
  shorter; and reads a made-up program's needs. It checks DirectX 8's
  three libraries are there only on an XP-era PC, each making its object,
  and that the scanner finds them. `common.unit.acm`, `common.unit.mci` and
  `common.unit.directshow` check MP3 and the mapper with the switches on
  and off.
- **Confidence:** published for the IDs. The file names of the card
  makers' libraries are from memory of the games that shipped them, and
  unconfirmed until one is seen.

## Used by

- **`sith`**, **`legoisland`**, **`scoobydoo`**, **`netimmerse`** (with A3D
  and no DirectSound) and **`yahtzee`** (no DirectSound, which its Miles
  library might choose over `waveOut`).
- `nfs` has a DirectX of its own
  ([its README](../../engines/nfs/games/nfs3/README.md)).

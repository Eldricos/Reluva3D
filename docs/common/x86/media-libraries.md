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
  there are `glide.dll`, `glide2x.dll` and `glide3x.dll`.
- **`x86::MediaScanner`**, and `reluva-tool media-needs <folder>` with it:
  for each program and DLL in a folder,
  - the libraries it imports, and those it only names in its data, in 8-bit
    or 16-bit characters, as one loaded with `LoadLibrary` is (but for its
    own name, which a DLL's export directory holds);
  - each function imported that nothing stands in for, or that does nothing;
  - the COM interfaces and classes whose IDs it holds, and which of those
    are missing;
  - with `-unbound`, for each DLL it imports from, the system's too, how
    many of its imports the loader would leave unbound, those not listed
    already, and whether a file of that name is in the program's folder,
    as the DLLs a game came with are.

  The libraries it names are DirectX's, to Direct3D 9 and its D3DX
  (`d3dx9_24.dll` to `d3dx9_43.dll`), DirectInput 8, XInput, DirectPlay 8
  and DirectPlay Voice; OpenGL, 3dfx's, the card makers' and Windows' own;
  RAD's Bink and the Miles Sound System (`mss32.dll`); and the C and C++
  runtimes Visual C++ programs came with (`msvcp60.dll`, `msvcp70.dll`,
  `msvcp71.dll`, `msvcr70.dll`, `msvcr71.dll`). Nothing stands in for
  XInput, DirectPlay 8 and DirectPlay Voice, Miles or MSVCP70 yet, so
  they read as missing, though a game's own copy of one may run in the
  interpreter, as `yahtzee`'s Miles does. Direct3D 9 has
  [a stand-in](direct3d9.md), its recording device; `d3dx9_27.dll`
  [one](d3dx9.md) for the functions a game of 2006 calls, and Bink
  [one](bink.md) for its player's ten; D3DX's other versions are
  missing.

  It looks at 32-bit Windows programs. A packed or encrypted one shows only
  what its unpacker needs. An ID may be there because a library was linked
  in whole, so one that's missing isn't always one that's used. A name in
  the data may be left over: one a linker left among the imports' names is
  read as a library loaded by name. Functions a program finds with
  `GetProcAddress` aren't imports, and nor are a DLL's delay-loaded ones,
  which its own code binds through `LoadLibrary` and `GetProcAddress` when
  one is first called, so `-unbound` doesn't count them; their library is
  named, as its name is in the data (`mss32.dll` in Star Trek: Legacy's
  `binkw32.dll`).

## How it works

The scanner makes a process of its own with every library and every
stand-in of Reluva's shared code, and asks it, so its answers follow
what's there with no list to keep: a function by what the loader would
bind it to (`Win32Process::binding`, [windows.md](windows.md)), an
interface by what `ComHost::define` has recorded
(`Win32Process::comInterfaces`), a class by making one, a library by
whether `LoadLibrary` would find it. Only the names of what's worth
reporting are a list of its own. Nothing of a program is loaded or run.

Its process asks for these, each where its documentation says to: a drive
(whose folder nothing reads, as nothing runs), host threads, the era's
GDI, these libraries with every `Machine` option (A3D, 3dfx's OpenGL, a
Voodoo 2, and a mixer for wave and MIDI output, DirectMusic and
DirectShow), DirectX 8's Direct3D, DirectInput and DirectSound, Windows
Sockets without a network, Windows XP's calls, MSVCRT, MSVCR70 and
MSVCR71, and Reluva's own MSVCP60 and [MSVCP71](msvcp71.md). No host asks for all of them, and some
leave one out on purpose (no DirectSound, say): what it calls unbound is
the least a host leaves with the shared stand-ins alone, as one that asks
for less leaves more. A host's own stand-ins may bind more, as `yahtzee`'s
file dialogs (COMDLG32) and `WinHelpA` do.

All of them together are more functions than a processor has room for
unless it's asked for more (`Cpu`'s `maxNatives`): 6,691, of the 16,384
the scanner makes room for. No one PC had them all; a host that gives its
game more than fit is warned of each that doesn't.

What a host provides after making its `MediaLibraries` stands in place of
theirs, as the last stand-in for a function is the one that's called.

## Sources and checks

- The interfaces' and classes' IDs are those of Microsoft's headers in the
  Windows SDK (`ddraw.h`, `d3d.h`, `dsound.h`, `dinput.h`, `dmusicc.h`,
  `strmif.h`, `amstream.h`), checked against its version 10.0.22621, and
  the DirectX 8.0 SDK's `dmusici.h`. Direct3D 9's (`d3d9.h`), DirectSound
  8's and DirectInput 8's classes (`dsound.h`, `dinput.h`) and DirectPlay
  8's (`dplay8.h`, `dpaddr.h`) are as mingw-w64's headers and Wine's have
  them, which agree; DirectPlay Voice's (`dvoice.h`) as Wine's has them,
  mingw-w64 having none. Microsoft's own copies of these weren't seen.
- D3DX's IDs change with its version (`ID3DXEffect` has three in
  mingw-w64's `d3dx9effect.h`), so none are listed: a program holding one
  shows only its library.
- `common.unit.media_libraries` calls every method of every interface, and
  has the list of those that would end a program's run, which only gets
  shorter; and reads two made-up programs' needs: one of DirectDraw's
  time, and one of Direct3D 9's with the imports the loader would leave
  unbound, beside a DLL that holds its own name. `common.unit.x86` checks
  that what `Win32Process::binding` says of a made-up DLL's imports is
  what loading it leaves missing.
- `reluva-tool media-needs -unbound` was run on the 48 programs and DLLs
  of Star Trek: Legacy's install, as released and patched to 1.1 and 1.2,
  and gave what loading each into a process set up the same way leaves
  unbound.
- The DLLs' names: D3DX's, XInput's, DirectPlay 8's and DirectPlay
  Voice's are those Wine reimplements under the same names (its `dlls`
  folder); of them only `d3dx9_27.dll` and `xinput9_1_0.dll` have been
  seen, with Star Trek: Legacy.
- **Confidence:** published for the IDs, the functions and those DLLs'
  names. The file names of the card makers' libraries are from memory of
  the games that shipped them, and unconfirmed until one is seen.

## Used by

- **`sith`**, **`legoisland`**, **`scoobydoo`**, **`netimmerse`** (with A3D
  and no DirectSound) and **`yahtzee`** (no DirectSound, which its Miles
  library might choose over `waveOut`).
- **`stlegacy`**: DirectInput 8 for Star Trek: Legacy's program, in a
  probe of how far its start gets, and `reluva-tool media-needs -unbound`
  for what its files call that nothing stands in for
  ([running.md](../../engines/stlegacy/systems/running.md)).
- `nfs` has a DirectX of its own
  ([its README](../../engines/nfs/games/nfs3/README.md)).

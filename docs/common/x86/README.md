# The x86 emulator

## What it is

Some games' own 32-bit Windows code, DLLs or whole programs, is run as it
shipped rather than reimplemented: in an emulator of the x86 processor,
with stand-ins for the parts of Windows, DirectX and the libraries it
calls. The code stays in the user's copy, on any machine Reluva builds
for. It's new code, written from Intel's published instruction set
reference and Microsoft's published PE/COFF specification and API
documentation. It's all in `src/emulation/x86/`.

| Page | What it covers |
|---|---|
| [cpu.md](cpu.md) | The processor: the integer instructions, the x87 unit, native functions, and the decoded-instruction cache |
| [cpu16.md](cpu16.md) | A 16-bit processor with segments, for Windows 3.1's own programs |
| [ne-loader.md](ne-loader.md) | Loading Windows 3.1's own programs and DLLs for it |
| [win16.md](win16.md) | Windows 3.1 for its own programs: `KERNEL` and DOS |
| [win16-windows.md](win16-windows.md) | Its windows, menus, dialogs and drawing: `USER` and `GDI` |
| [win16-multimedia.md](win16-multimedia.md) | Its sound and music: `MMSYSTEM` |
| [jit.md](jit.md) | Native code for the cache's blocks, on x86-64 |
| [windows.md](windows.md) | A Windows process: loading, KERNEL32, files, the C runtimes (MSVCRT, MSVCR70 and 71), USER32 and GDI32, the registry, COM, input, threads |
| [exceptions.md](exceptions.md) | Exceptions: C++'s, C's `__try`, `longjmp`, and the program's own faults |
| [media-libraries.md](media-libraries.md) | The graphics, sound and input libraries given at once, and what a program needs of them and of every DLL it imports from |
| [directx.md](directx.md) | DirectDraw, Direct3D 1 to 3, 7 and 8, and DirectInput, to version 8 |
| [wing.md](wing.md) | WinG's bitmaps, blits, halftone palette and brushes, on GDI |
| [dciman.md](dciman.md) | DCI: the screen's memory, on DirectDraw's primary surface |
| [opengl.md](opengl.md) | OpenGL 1.1, its extensions and GLU, drawn by Direct3D's pixel code |
| [dsound.md](dsound.md) | DirectSound, to version 8, and DirectSound 3D, on Reluva's mixer |
| [cdaudio.md](cdaudio.md) | MCI's CD audio, from a disc image's or ripped tracks |
| [mci.md](mci.md) | MCI: sounds, music, movies and CDs played by commands |
| [mciwnd.md](mciwnd.md) | Video for Windows' movie window, playing AVI files |
| [video-compression.md](video-compression.md) | Video for Windows' codecs, and `DrawDib` |
| [avi-file.md](avi-file.md) | Video for Windows' files: AVI files read by their streams |
| [direct3d9.md](direct3d9.md) | Direct3D 9 as a recording device: one capable card's answers, resources with real pitches, each frame's calls kept |
| [d3dx9.md](d3dx9.md) | D3DX9: the version check, matrices, textures from DDS and TGA files, filled, filtered and saved, and effects read from their text |
| [bink.md](bink.md) | Bink's player, `binkw32.dll`, on Reluva's Bink decoder |
| [d3drm.md](d3drm.md) | Direct3D Retained Mode, on the DirectDraw and Direct3D stand-ins |
| [a3d.md](a3d.md) | Aureal A3D, on Reluva's mixer |
| [dplay.md](dplay.md) | DirectPlay 3: sessions over TCP/IP between copies of Reluva |
| [winsock.md](winsock.md) | Windows Sockets, 1.1 and 2.2: TCP and UDP for programs that use the network themselves |
| [joystick.md](joystick.md) | WINMM's joysticks, from the player's game controller |
| [mci.md](mci.md) | WINMM's MCI: CD audio, waves, MIDI files and movies, by message or in words |
| [directmusic.md](directmusic.md) | DirectMusic's COM objects: loader, segments, performance and port |
| [directshow.md](directshow.md) | DirectShow's filter graph: films and sound files played |
| [midi-out.md](midi-out.md) | WINMM's MIDI output and streams, on a synthesizer |
| [acm.md](acm.md) | The Audio Compression Manager: waves converted between PCM and ADPCM |
| [mixer-device.md](mixer-device.md) | WINMM's mixer functions, and the volumes the sound devices share |
| [play-sound.md](play-sound.md) | WINMM's PlaySound |
| [wave-out.md](wave-out.md) | Windows PCM buffers and completion callbacks |
| [play-sound.md](play-sound.md) | WINMM's PlaySound: one sound at a time, from a file, memory or a resource |
| [wing.md](wing.md) | WinG: bitmaps a program draws into by itself, and halftones |
| [midi-out.md](midi-out.md) | Windows MIDI messages and streams, on Reluva's synthesizers |
| [msvcp60.md](msvcp60.md) | Visual C++ 6's C++ library, rebuilt with its layouts |
| [msvcp71.md](msvcp71.md) | Visual C++ .NET 2003's C++ library, rebuilt with its layouts |
| [disasm.md](disasm.md) | A disassembler, for studying a game's executable |

## What Reluva supports

- MMX, but no SSE or 3DNow! (the games of the time rarely need them).
- The interpreter checks each memory access. Instructions are decoded
  once and kept: see [cpu.md](cpu.md#the-decoded-instruction-cache).

## Sources and checks

Each page says where its facts came from and how it's checked. The tests
are in `tests/common/` (`common.unit.x86`, `common.unit.jit`,
`common.unit.windows`).

- `reluva-tool x86-run <dll> [-call Export args...]` loads a DLL and runs
  its start-up and, if asked, an export. An argument `table` passes a
  table of functions that print each call made to them. It's for seeing
  how far a game's DLL gets and what it asks of the engine. A failure
  prints the addresses of the last instructions run.
- `reluva-tool media-needs <folder> [-all] [-unbound]` lists, for each
  program and DLL in a game's folder, the libraries it needs and which of
  them Reluva has; with `-unbound`, every import the loader would leave
  unbound with every stand-in of Reluva's shared code, before anything is
  run ([media-libraries.md](media-libraries.md)).
- **Confidence:** published unless marked.

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`stharbinger`**: the disassembler, for Harbinger's `DEEP.EXE`
  ([disasm.md](disasm.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
- **`legoisland`**: LEGO Island's whole program, played through
  ([running.md](../../engines/legoisland/systems/running.md)).
- **`sith`**: Jedi Knight's whole program, in a trial of how far it gets
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`nfs`**: Need for Speed III's whole program, with its threads, drives,
  DirectX of its own and its Voodoo renderers on the Glide stand-in
  ([its README](../../engines/nfs/games/nfs3/README.md)).

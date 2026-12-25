# James Bond 007: Nightfire: the modules' imports against Reluva's x86 stand-ins

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Whether Reluva's x86 emulator can already bind every function the game's
modules import, checked by name. No game code was loaded or run: a small
program built against Reluva's own library made a `Win32Process` and
asked `provides(dll, name)` of each import. How to make it again is in
[REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#working-files-not-included).
The counts are of the library when it was checked.

## What was asked

Each import of the 18 DLLs and of `Bond.exe` that goes to Windows or to
the C runtime (Reluva stands in for `msvcrt.dll`, so calls into it count):
1,524 in all, 9 of them `Bond.exe`'s. The other 578, between the game's
own modules and the libraries it ships, all bind to those modules'
exports *(confirmed against the export tables)*.

Every setup had the C runtime (`x86::addMsvcrt`), the media libraries,
Direct3D 8, DirectSound 8 and Winsock. On top of that:

| Setup | Imports not stood in for |
|---|---:|
| that alone | 239 |
| and host threads (`useHostThreads`) | 132 |
| and a drive (`addDrive`) | 120 |
| and Windows XP's calls (`provideXpCalls`) | 45 |

## What the fullest setup lacks

26 of the 45 are `d3dx8d.dll`'s and `msvcrt.dll`'s own imports, 15 and
11. They don't count: nothing loads `d3dx8d.dll` (see
[modules.md](modules.md)), and Reluva stands in for `msvcrt.dll` rather
than loading the game's copy. The other 19:

- `FatalAppExitA`, imported by 12 modules (and by `d3dx8d.dll`) from
  their statically linked C runtime's fatal-error path. It only runs
  after a runtime failure, but it has to bind.
- `RenderD3D.dll`: `GetQueueStatus`, and `OLEAUT32`'s `SysAllocString` and
  `SysFreeString` (by ordinal, 2 and 6).
- `engine.dll`: the three clipboard calls (open, get data, close).
- `vorbis.dll`: the C runtime's `ldexp`.

All are small. `Bond.exe`'s nine all bind; Reluva replaces it anyway.

## What else the game needs of the emulator

From the modules' code and imports *(inferred unless marked)*:

- **Threads from the start:** the Gearbox DLLs' statically linked C
  runtime needs thread-local storage and threads before the game runs.
- **Direct3D 8**, through `RenderD3D.dll`: its first hosted user.
- **DirectShow** with the program's own renderer filter, for every movie
  and video texture: the largest gap.
- **DirectSound 8**, through `Audio.dll` (`DSOUND` ordinal 11): plain
  buffers and notifications.
- **Winsock**, for multiplayer; GameSpy's servers are gone.
- **Input:** window messages, the cursor re-centred each frame, mouse
  settings through `SystemParametersInfoA`, and the joystick through
  `joyGetPosEx`.
- **The current folder** set to the install, the per-user folder from
  `SHGetFolderPathA`, and the registry's region and display values.
- **Memory:** the images of the DLLs that load come to 35.4 MiB, before
  any heap; `engine.dll`'s is 27.7 MiB of it, almost all zero-filled data,
  by their PE headers.
- **Placement:** ten DLLs want 0x10000000, two 0x45000000, and
  `engine.dll`'s image covers `RenderD3D.dll`'s base; all have relocations,
  so the loader's relocating handles it *(confirmed for the relocation
  tables)*.

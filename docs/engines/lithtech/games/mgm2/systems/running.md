# Mini Golf Master 2: running the game's own program

> **Status:** not started · **Code:** none yet · **Checked against:** runs of `client.exe` in the x86 emulator with a throwaway host, and the programs' code · **Confidence:** confirmed unless marked

## Overview

The plan is for Reluva to run `client.exe` in its x86 emulator, with
[Windows](../../../../../common/x86/windows.md) and
[DirectX](../../../../../common/x86/directx.md) stood in for, as LEGO
Island and Jinx at the Sphinx run. This page says how the game is started,
what it does as it runs, and what the emulator lacks for it.

## How it works

### Starting it

The player starts `MiniGolf.exe`, the game's launcher, which shows display
options and then starts `client.exe` with a command line (0x404ef6 on, in
`MiniGolf.exe`) *(from the code)*:

- `-windowtitle "Mini-Golf Megaworld"`;
- `-exedir` and the game's folder;
- `-rez` three times: for `Music.rez`, for `MiniGolf.rez`, and for the
  game's folder itself. The first two can be in `MiniGolf\` on the CD
  instead, by what the registry says *(inferred)*. A fourth, for a patch,
  is added if the registry names one (`PatchRez`, in
  `Software\3LV Games\MiniGolf Launcher\1.0`);
- the display options, as `++` and a console variable's name and value:
  `RenderDll`, `CardDesc`, `Renderer`, `screenwidth`, `screenheight` and
  `screendepth` (0x4035f0 to 0x403685).

`client.exe` runs without `MiniGolf.exe`, given that line:

- **The third `-rez` matters.** Without it `default.cfg` isn't found, so
  no key works in play, and the engine's messages show over the picture.
- **The game has to be in a folder.** With `-exedir "C:\"`, the program
  didn't find `de_msg.dll` and stopped.
- **The display options can be left out.** The program then takes
  `d3d.ren`, at 640 x 480 in 16 bits.

### What it loads

`client.exe` opens the archive, then loads `cshell.dll` (and `CRes.dll`,
its texts) and `d3d.ren`. When a hole is chosen it loads `object.lto` (and
`SRes.dll`), and connects to a server of its own inside the same program.
`server.dll` isn't loaded, and nothing goes over the network. It asks for
`de_msg.dll`, `cshell.dll` and `object.lto` by their whole paths, and for
the last of them twice.

It calls itself "LithTech build 25.1NMC" as it starts. It draws with
Direct3D 6 (`IDirect3DDevice3`), plays through Miles on DirectSound, and
reads the keyboard and the mouse in play with DirectInput. The menus take
the keyboard from the window's messages *(inferred: they worked while
DirectInput didn't)*.

### Settings and saves

Every setting is a console variable, a name and a value in quotes. Key
bindings are lines of the same files:

| File | What | When |
|---|---|---|
| `default.cfg` | The first settings and the key bindings, by DirectInput's key numbers | Read at each start |
| `autoexec.cfg` | All settings, the display's among them, and the bindings | Written at a clean exit; read at each start |
| `game.cfg` | The profile named `game`: settings, and each course's progress (`completed_…`, `belowpar_…`, `unlock_…`) | Written as a hole starts |
| `save\game\AutoSave\gameinfo.nmc`, `save\game\__LastSave\gameinfo.nmc` | Not known | Written in play |

All are in the game's folder.

### What the emulator lacks

What the throwaway host had to add or change, each in shared code:

- **DirectInput: an empty data format.** The engine tries each device
  with a `DIDATAFORMAT` of no objects before the real one (0x1cd4358 to
  0x1cd4391). `SetDataFormat` refuses it, so the game drops the keyboard
  and the mouse.
- **`LoadLibraryA` by a whole path** looks for a library already loaded by
  that path, not by its file's name, and loads it again. `object.lto` was
  there twice, and the first copy crashed on a pointer only the second had
  been given.
- **`LoadLibraryExA` for a library's resources only** gives nothing for one
  that isn't loaded yet, as `CRes.dll` and `SRes.dll` aren't.
- **`FindFirstFileA` in a folder the saves folder also has** lists only
  the saves folder's. From its second start the game found no
  `MiniGolf.rez`, and quit after four frames.
- **Calls not stood in for:** DirectPlay's ordinals 1 and 2
  (`DirectPlayCreate` and `DirectPlayEnumerateA`); `SetPriorityClass`,
  `HeapCompact`, `GetUserDefaultLCID`, `EnumSystemLocalesA`,
  `FatalAppExitA` and `GetDoubleClickTime`.
- **What a host has to ask for:** the later Windows calls
  (`provideXpCalls`, for `GetTempFileNameA` and `LoadLibraryExA`), GDI
  drawing (`useEraGdi`, for `Rectangle`), Winsock with no network, and
  `mss32.dll` loaded before `client.exe`.

### How fast it runs

At 640 x 480, with Direct3D drawn on the processor by a four-core machine:
about 100 to 120 frames a second in the menu, and 40 to 77 on the holes of Wood
Ridge A with two more copies running.

## In Reluva

Not done yet: the engine shows an empty screen. What was tried is above,
and the phases are in [PLAN.md](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** `MiniGolf.exe` and `client.exe` at the
  addresses given; the files the program opened, the libraries it loaded
  and the calls it made as it ran.
- **How it was checked:** by the pictures it drew. The main menu, the
  course selection, the nine holes of Wood Ridge A in practice, and a
  putt: the meter swings, the ball rolls, the camera follows it and the
  next putt is set up. The keyboard and the mouse each played one.

## Open questions

- **The panels under the course flicker.** The game draws them only when
  they change, and each of the screen's buffers keeps an older picture.
- **The menu's pointer stays near the left edge,** though clicks reach the
  menu.
- **One start of three stalled** as the game connected to its own server,
  before the changes above were all made. The nine since haven't.
- **Nobody has listened to the sound.** Buffers are filled and played.
- **What `gameinfo.nmc` holds,** and where the hall of fame is kept.

# Mini Golf Master 2: running the game's own program

> **Status:** not started · **Code:** none yet · **Checked against:** runs of `client.exe` in the x86 emulator with a throwaway host, and the programs' code · **Confidence:** confirmed unless marked

## Overview

The plan is for Reluva to run `client.exe` in its x86 emulator, with
[Windows](../../../../../common/x86/windows.md) and
[DirectX](../../../../../common/x86/directx.md) stood in for, as LEGO
Island and Jinx at the Sphinx run. This page says how the game is started,
what it does as it runs, and what it needs of the emulator.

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

### What it needs of the emulator

- **DirectInput: an empty data format.** The engine tries the keyboard and
  the mouse with a `DIDATAFORMAT` of no objects before the real one, and
  drops a device that refuses it (0x1cd4358 to 0x1cd4391).
- **One `object.lto`.** Asked for twice by its whole path, it has to be the
  same library both times. With two, the first crashes on a pointer only
  the second has been given.
- **Libraries only to be read.** `cshell.dll` and `object.lto` map
  `CRes.dll` and `SRes.dll` for their texts, as data files
  (`LoadLibraryExA` with flags 0xa: 0x100996a2 in `cshell.dll`, 0x10085142
  in `object.lto`).
- **Searches that see the game's files and the saves together.** The game
  finds `MiniGolf.rez` with `FindFirstFileA`, in the folder it writes its
  settings in. Without it, it quits after four frames.
- **What a host has to ask for:** the later Windows calls
  (`provideXpCalls`, for `GetTempFileNameA`, `LoadLibraryExA` and others),
  GDI drawing (`useEraGdi`, for `Rectangle`), Winsock with no network, and
  `mss32.dll` loaded before `client.exe`.

It imports DirectPlay's ordinals 1, 2 and 4, for games over a network, and
called none of them in the menus or on the holes. The first two aren't
stood in for.

### A request lost between two threads

Now and then the game stops as a hole loads, and waits forever. It's a
fault of its own, which a slower machine shows more often *(inferred)*:

- The main thread asks a loader thread for a file by a message, and looks
  for the reply every 2 ms (0x1cde500). If the loader's queue holds a
  request for that file already, or its reply is waiting, it sends none
  and only waits (0x1d0ec60) *(from the code)*.
- The loader sends its reply first (0x1d0edf2), and takes the request off
  its queue after (0x1cde978) *(from the code)*.
- A main thread that wakes between the two, and wants the same file again,
  finds the old request still there. It sends nothing, and the reply it
  waits for has come already.

One start of 18 stopped at that place, its messages not looked at. With
delays put in on purpose two of 19 did, and the messages went in that
order in both.

### How fast it runs

At 640 x 480, with Direct3D drawn on the processor by a four-core machine:
about 100 to 120 frames a second in the menu, and 40 to 77 on the holes of
Wood Ridge A with two more copies running.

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
  next putt is set up. The keyboard and the mouse each played one. The
  nine holes and the keyboard's putt were run with nothing stood in for by
  the host.

## Open questions

- **The panels under the course flicker.** The game draws them only when
  they change, and each of the screen's buffers keeps an older picture.
- **The menu's pointer stays near the left edge,** though clicks reach the
  menu.
- **Nobody has listened to the sound.** Buffers are filled and played.
- **What `gameinfo.nmc` holds,** and where the hall of fame is kept.

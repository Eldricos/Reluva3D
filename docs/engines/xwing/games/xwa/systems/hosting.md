# X-Wing Alliance: running the retail program

> **Status:** partial · **Code:** `src/engines/xwing/host/`, `src/engines/xwing/tools/host.cpp` · **Checked against:** the retail `XWINGALLIANCE.EXE` run in Reluva's x86 emulator, and its code · **Confidence:** seen, not traced unless marked

## Overview

The plan's way B ([PLAN.md](../PLAN.md#two-ways-to-play-the-game)):
`XWINGALLIANCE.EXE` run as it shipped in Reluva's x86 emulator
([docs/common/x86/](../../../../../common/x86/README.md)), with
`TGSMUSH.DLL` from the install playing its movies.

## How it works

### Its machine

The install is drive C, what the game writes going to a save folder:
`config.cfg`, its settings, and a pilot's `.plt`. A CD's files are drive
D, under the CD's volume label. `skipintro` on the command line leaves
out the opening movies.

### What it asks Windows for

It imports DirectDraw, DirectInput, DirectSound and DirectPlay (each by
its first export's number but DirectDraw), WINMM, `TGSMUSH.DLL` and the
usual KERNEL32, USER32, GDI32, SHELL32, ADVAPI32 and ole32
*(confirmed)*. What it needed that no game before it had:

| Call | Where | What Reluva answers |
|---|---|---|
| `GlobalReAlloc` | `0x4c9e6c` | A larger block |
| `_hread` on a drive's file | `0x4c9c08` | The file's bytes; without them flight has no pictures |
| `GetVerticalBlankStatus` | `0x506ab6` | A 60 Hz display by the clock: each frame of flight waits for a blank to begin *(from the code)* |
| `ShowWindowAsync` | `0x53fc37` | Shows the window: a second copy brings the first forward *(inferred)* |
| `CreateDCA`, `SetTextCharacterExtra` | `0x53fc85`, `0x53fd11` | The screen's, for a message drawn straight on it |
| `DirectPlayCreate`, `IDirectPlay4`, `IDirectPlayLobby3` | `0x532c7b`, `0x532490` | The emulator's DirectPlay, over TCP/IP ([multiplayer.md](multiplayer.md)) |
| `IDirectInputDevice2`'s effects | `0x433310` | The controller's motors ([controls.md](controls.md#force-feedback)) |
| `ShellExecuteA` | `0x503e8c` | Fails: no web browser is opened |

Nothing stands in for `mciSendCommandA`, `auxGetNumDevs`,
`auxGetDevCapsA` and `auxSetVolume` (WINMM, the CD's own audio): no run
has called them.

### Its CDs

CD 1 has the speech and movies of the prologue and of joining the
Rebellion, missions 0 to 8; CD 2 those of the battles. The program calls
one check (`0x52c730`), its argument 0 for CD 1 or anything else for
CD 2. The check opens `DISK1.ID`, at the
CD's root or in `ALLIANCE`, or `DISK2.ID`, then
`WAVE/REBEL_PILOT1/A0P1001.WAV`, and answers whether both were there
*(from the code)*. It's called for two reasons:

- **To have the CD a mission needs**, asking the player for it if it
  isn't there (`0x5206d0`, `0x523cc7`, `0x56dc5d`, `0x57669c`). Reluva
  jumps from the check's start to code of its own that puts that CD in
  the drive, so the game never asks.
- **To see which CD is there**, first CD 1, then CD 2, as the front end
  begins, at the start and after each flight (`0x55b24d`), and before
  each flight (`0x574b40`). The CD is left as it is, or the battles would
  be flown without their speech.

### Drawing

A new pilot flies with the game's software renderer, at 640 by 480 in
16-bit colour. Direct3D 1, with execute buffers, is a choice in its
options (`use_3d_hardware1` in `config.cfg`).

Through the emulator's Direct3D the same scene has the same shapes in the
same places, its textures smoothed and its panels see-through, where the
software renderer's are solid. It's darker too, as the original is: the
hangar's floor in a recording of it averages 96, 102, 110 of 255, and in
Reluva 98, 104, 110 at the darkest *Brightness* *(confirmed)*. It draws its text and gauges as
triangles, each a whole number of pixels, and resets the depth under a
panel by drawing it with a depth test that always passes.

`screenres1` picks flight's size (`0x504646`): from 0 to 5, 640 by 480,
800 by 600, 1024 by 768, 1152 by 864, 1280 by 1024 and 1600 by 1200. At
one the display hasn't got, flight doesn't start. The width then goes three places, and how far the
view is zoomed and how large its gauges are go by the setting
(`0x5092e0`), not by the width *(from the code)*. So a wider picture shows
more at the sides, its gauges at its edges *(confirmed)*, by seeing it.
Only Direct3D does it whole. The software renderer skips the pixels its
solid panels will cover, by a mask of them, and the mask's pieces are
placed as for 640 by 480 at every size (`0x461526`, their corners at 531,
94, 359 and 441 across) *(from the code)*. So at any larger size the
picture has black gaps where the panels would be at 640 by 480
*(confirmed)*: that's the game's own.

So are the blue striped bars it draws from 1024 by 768 up. The mask is
kept as runs in a buffer of 8,000 bytes (`0x596678`), at least 2 bytes a
row and 2 more for each 255 pixels across (`0x462850`). That's enough up
to 800 by 600; 1024 by 768 takes over 9,220 and 1600 by 1200 over 19,204.
The rest lands in the next buffer, the 470 by 11 pixels the messages at
the top are written in (`0x5966c8`), and is drawn as its first rows
*(from the code)*: 3 of them at 768 lines and 8 at 1024. At 1200 lines it
fills all 11 and reaches the next box, two thirds down *(confirmed)*, by
the bars' places, heights and repeats.

*HUD Color* is Direct3D's alone: the panels' colour (`0x5a2228`) is given
to their textures, and the software renderer draws their pictures as they
are (`0x429910`) *(from the code)*.

Empty space isn't black but (0, 0, 8) of 255. Both renderers clear the
picture to the colour the game keeps for see-through pixels (`0x462a50`,
`0x4465b0`), which it picks as the nearest to a blue of 2 in 63
(`0x430510`) *(from the code)*.

### Its frame rate

Each frame of flight waits until 8 units of 4 ms (`0x507710`) have gone
by since the last one began (`0x509a73`, `0x509a97`), then for the
display's blank: 31 frames a second at most *(from the code)*. It then
moves everything by the time that went by.

With that wait patched out for a trial, the ship left the hangar at the
same speed, 4.48 units of place to one of time either way. But only a few
frames came faster, as the emulated program takes most of the time
itself; and turning, the computer pilots and hits at a shorter step
weren't compared. So Reluva leaves the wait as it is.

## In Reluva

- **`GameProcess`** (`src/engines/xwing/host/game_process.cpp`): the
  process, its drives and its devices.
- **`Player`** (`src/engines/xwing/host/player.cpp`): the process on a
  thread of its own, taking the window's input at each frame and as it
  waits for messages, and giving its frames, 60 a second at most, and its
  sound. Paused (Pause/Break, or the window left), the program and its
  clock stop. Left, its window is closed, and it ends by itself; in
  flight it doesn't, and is stopped.
- **`XwingEngine`** (`src/engines/xwing/xwing.cpp`): the window. How the
  game is flown: [controls.md](controls.md).
- **`reluva-tool xwing play`** plays by that engine for some seconds,
  from a script of keys, clicks and mouse movement, keeping pictures and
  sound; `-pause` pauses it, `-net` gives it the network (`-poor` makes
  it a poor one), and `-forces` a controller that says what forces it's
  asked for.
- **`reluva-tool xwing host`** runs it for some seconds with keys and
  clicks at set times, keeping pictures (`-frames`), the sound (`-wav`)
  and the files it opened (`-files`). `-pad` connects a controller at
  rest: the game asks for a joystick before it lets a pilot fly.

Played so, and in Reluva's window: the opening movies, a pilot made and
found again the next time, the first mission launched and flown by mouse
and by arrow keys, a skirmish, a pause of five seconds, and the game's
menu in flight. Run by `host` on an import of both CDs, the front end works, and the campaign's
first mission and a skirmish are flown at 25 to 31 frames a second by the
software renderer, on a 4-core Linux machine. Each of the campaign's 53
missions was launched and flown for about half a minute by `play`.

`play -gpu` draws on the graphics card, and `-set` sets any of the
launcher's options.

### On the graphics card

*3D Drawing* in the launcher has the 3D drawn on the graphics card. The
program is set to use Direct3D as it reads its settings, its triangles
are kept ([directx.md](../../../../../common/x86/directx.md#scenes-for-the-gpu)),
and `x86::SceneGpu` draws them, the size of the game's picture or two to
four times it, smoothed. The program then saves Direct3D as its own
setting. For release 1.0 only; on another, the game's own setting decides.

*Widescreen* changes the width as the program has chosen it
(`GameProcess::useWidescreen`): 16:9 is 854 by 480. The front end, 640 by
480, stays in the middle. With no graphics card, both are left out and
the game draws by its own settings.

## Sources and checks

- **Where the facts come from:** `XWINGALLIANCE.EXE`'s imports, its code
  at the addresses given, and what it did when run.
- **How it was checked:** by the pictures and sound of runs, by eye and
  by measure; and against a recording of the original drawing by
  Direct3D ([TESTING.md](../TESTING.md#against-a-recording)).

## Open questions

- Whether a whole mission's timing is the original's: only the start of
  some was compared ([TESTING.md](../TESTING.md#against-a-recording)).

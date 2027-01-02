# The Windows engine

Engine id `windows`, in `src/engines/windows/`. It plays Windows games
that need no engine of their own: each game's own program, run on
[Reluva's Windows](../../common/x86/windows.md), as its
[record](records.md) says. It's meant for a family of games, each with a
folder of its own here.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Flight Unlimited Demo](games/flightunlimiteddemo/README.md) | `flightunlimiteddemo` | Looking Glass Technologies, 1996 | Windows 95 | The demo, as its installer leaves it | Experimental: the office, its tour, and quitting; flying not reached yet |
| [Unreal Tournament 2003 Demo](games/ut2003demo/README.md) | `ut2003demo` | Atari, 2003 | Windows XP | Demo build 2206, as its installer leaves it | Experimental: its intro, menus and a match on DM-Antalus; sound and network play not checked |
| [Quake II Test](games/quake2test/README.md) | `quake2test` | id Software, 1997 | Windows 95 | Test 3.00, as its archive has it | Experimental: its recorded demo, menus and a game, by its software renderer; OpenGL plays the demo, on the MiniGL too; sound not checked |

## Where it stands

Flight Unlimited's demo runs from its start-up notice through its office
and its tour, by the mouse, and quits through its screens of the full
game. Its lessons and flying haven't been reached yet. See its
[README](games/flightunlimiteddemo/README.md).

Unreal Tournament 2003's demo runs its intro and its menus, drawn by
Direct3D 8, and an Instant Action match against bots. Its sound and
network play haven't been checked. See its
[README](games/ut2003demo/README.md).

Quake II's test plays its recorded demo, its menus and a game started
from them, drawn by its software renderer; its OpenGL renderer plays
the demo too, also on 3dfx's MiniGL. Its sound hasn't been
checked. See its
[README](games/quake2test/README.md).

## Using it

Add the game's folder in the launcher, as its installer left it; each
game's README says which files it needs. What the game writes goes to
its saves folder, its own files unchanged. The window shows the game's
picture, scaled to it. The mouse, the keyboard and a joystick go to the
game as on Windows. Losing the window's focus pauses the program, and
closing the window asks first. *Game Options* has the machine the game
is told it runs on: its processor, clock, release of Windows and memory
([processor profiles](../../common/x86/cpu-profiles.md)). With none
chosen, it gets its record's release of Windows. *Graphics* has
*Texture Filtering* and *Texture Detail* (`texture_filtering`,
`lod_bias`), for the game's mipmapped Direct3D and OpenGL textures
([directx.md](../../common/x86/directx.md#texture-detail)). *Game
Speed* (`game_speed`, Game Settings) runs the game in slow motion or
fast-forward, from 25% to 400%, and the *Slower* and *Faster* shortcuts,
once bound, move it a step while it runs
([hosted-program.md](../../common/x86/hosted-program.md)).

## How it runs

The game's record gives its program and what the program needs. The
host (`host.cpp`) builds the process from that:

- **Drive C:** the game's folder, the program at its root. What the
  program writes is kept in the saves folder and read back from there
  first ([drives](../../common/x86/windows.md)).
- **Windows:** the stand-ins every engine has. The record's parts turn
  on the rest, by the names the
  [compatibility scan](../../common/x86/windows-needs.md) gives them:
  host threads, the era's GDI, the XP-era calls, the later C runtimes.
  It also turns on the PC's libraries: DirectX 8, A3D, DirectMusic and
  DirectShow.
- **Libraries:** the PC's media libraries
  ([media libraries](../../common/x86/media-libraries.md)), their sound
  at the launcher's volume, with Winsock and no network, or, where the
  record asks, a network reaching only the machine itself
  ([Winsock](../../common/x86/winsock.md#the-machines-own-network)).
- **Running:** on the
  [hosted program's runner](../../common/x86/hosted-program.md), 60
  frames a second at most. The pointer goes where it is in the main
  window's client area. Closing the window asks the program to close,
  and stops it after 3 seconds if it hasn't.
- **Programs it starts:** with the XP-era calls, a launcher's game, or
  the game started again, runs in a process made the same way. It runs
  in the same window while the program waits for it, or after the
  program ends if it doesn't wait, with the registry the one before left
  ([programs a program starts](../../common/x86/windows.md#programs-a-program-starts)).
  Closing the window while the program started runs stops both. Web
  pages and documents aren't opened.

What a record can say is on [records.md](records.md).

### Tools

`reluva-tool windows run <game folder> [seconds] [picture.ppm]` plays a
game without a window, for a developer working on its record. It plays
the record of the game found there. With `-program X.EXE` it plays any
program instead, with `-parts` naming the parts, as the scan names them
(`useHostThreads()`, `DirectX::offerPalettized()`). `-windows` gives the
release of Windows, `-cpu` the [processor](../../common/x86/cpu-profiles.md)
by its id (`pentium-iii`), and `-writes` the folder for the program's
writes. `-memory` gives the program's memory in MB and `-natives` the
room for native functions, as a record's `memoryMb` and `natives` do.
`-own-functions` runs the program's own functions where the record
names some to [replace](../../common/x86/replaced-functions.md), to
compare. `-set key=value,...` gives the player's settings it takes: the
Graphics page's `texture_filtering` and `lod_bias`. With `RELUVA_COUNT=1` the run ends with the
[counts](../../common/x86/cpu.md#counting-where-the-instructions-go),
their samples naming the stretches of code it runs most: where to look
for one to replace.
`-every` saves a picture every so many seconds. `-keys` and `-clicks`
give input at times of the run, each held a tenth of a second.
`-trace file` adds a line to the file for each stand-in called: its
name, where it was called from, and its first four arguments, each
with the text it points at, narrow or UTF-16, where it points at some.
The text is guessed from the bytes, so a number can show a string that
happens to lie there. It's the first thing to read when a program ends
without saying why: the last calls before `exit` show what it was doing.

`reluva-tool windows draft <game folder> <out folder>` drafts a record
for a game Reluva doesn't list, with the scan's verdict and a short run
([drafting.md](drafting.md)).

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how it runs them |
| [records.md](records.md) | What a game's record says, and how each part was worked out |
| [drafting.md](drafting.md) | `reluva-tool windows draft`: a developer's first draft of a game Reluva doesn't list |
| [games/flightunlimiteddemo/](games/flightunlimiteddemo/README.md) | Flight Unlimited's demo: its README, known differences, unconfirmed items, testing and how it was worked out |
| [games/ut2003demo/](games/ut2003demo/README.md) | Unreal Tournament 2003's demo: the same pages |

## Code

| Path | What |
|---|---|
| `windows.cpp` | The `MetaEngine` (each game by its record) and the `Engine`, which shows the program's frames |
| `records.h`, `records.cpp` | The records, and detection's table made from them |
| `host.h`, `host.cpp` | A record's process made and run on the runner |
| `draft.h`, `draft.cpp` | A first draft of a record for a Windows game Reluva doesn't list, for a developer ([drafting](drafting.md)) |
| `metadata/` | Each game's details for the launcher |
| `tools/` | `reluva-tool windows` commands (`files`, `run`, `draft`) |

## Tests

- `reluva-tests windows` runs its unit tests and its engine test
  (`tests/engines/windows/`):
  - `windows.unit.detection`: the records as detection's table, the
    launcher's hooks, and files of the right names but not the game's;
  - `windows.unit.host`: programs made in the test run as a game's,
    their writes in the saves, and the exit list's guard. A launcher
    starts its game in a folder below it, and either waits for it and
    writes its exit code, or ends first and has it run after, with host
    threads and without; without the XP-era calls the game isn't run;
  - `windows.unit.draft`: `windows draft` on a game made in the test
    ([drafting.md](drafting.md#sources-and-checks));
  - `windows.engine`: a folder that isn't a known release refused before
    anything runs.
- What they cover, and what to check by hand: each game's TESTING.md,
  [Flight Unlimited's](games/flightunlimiteddemo/TESTING.md) and
  [UT2003's](games/ut2003demo/TESTING.md).

## Terms

- **Record:** a release's entry in `records.cpp`: its files, its
  program, and what the program needs ([records.md](records.md)).
- **Part:** something a host turns on for a program, named as the
  compatibility scan names it.

# Mini Golf Master 2: running the game's own program

> **Status:** partial · **Code:** `src/engines/lithtech/host/`, `src/engines/lithtech/lithtech.cpp` · **Checked against:** runs of `client.exe` in the x86 emulator, and the programs' code · **Confidence:** confirmed unless marked

## Overview

Reluva runs `client.exe` in its x86 emulator, with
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
- **The game can't be in a drive's root.** The engine tells a folder from an
  archive by a search for its name (0x1d22f29), and Windows finds nothing
  for `C:\`. With `-rez C:\` the settings are still read, but no other file
  in the folder is: the hall of fame and the averages start empty each
  time.
- **A folder in quotes can't end in a backslash.** C's reading of a command
  line takes `\"` for a quote in the name, so with `-exedir "C:\"` the
  program doesn't find `de_msg.dll`, and stops.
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
the keyboard from the window's messages ([controls.md](controls.md)).

### The panels

A hole's picture is drawn anew each frame, in the window the panels leave.
The panels themselves are drawn only when something on them changes, once
into each of the display's buffers:

- The renderer asks for two buffers behind the screen, three in all, and
  flips once a frame.
- The client shell asks the engine how many there are behind the screen
  (0x1009ba0d in `cshell.dll`), and keeps that number plus one as how many
  buffers there are to draw in. The engine passes it on to the renderer,
  which reads it from the screen's surface (`GetSurfaceDesc`'s
  `dwBackBufferCount`, 0x100249ad in `d3d.ren`).

Told of none, the shell draws the panels into one buffer of the three, and
they flicker between the new picture and an older one.

### The pointer

The menu's pointer goes by the mouse's movement alone, as DirectInput gives
it. The program puts Windows' own pointer back in the middle of the screen
each time round its loop (0x1ca699f) and ignores `WM_MOUSEMOVE`. A count of
the mouse moves it by 2.3125 pixels, 0.04625 times 50 *(inferred from its
settings)*, and it stops at the screen's edges. After a key is pressed the
pointer hides; the next movement only shows it again.

### Settings and saves

What's in the files is in [cfg.md](../formats/cfg.md):

| File | What | When |
|---|---|---|
| `default.cfg` | The first settings and the key bindings, by DirectInput's key numbers | Read at each start |
| `autoexec.cfg` | All settings, the display's among them, and the bindings | Written at a clean exit; read at each start |
| `game.cfg` | The profile named `game`: settings, and each course's progress (`completed_…`, `belowpar_…`, `unlock_…`) | Written as a hole starts |
| `stats\<COURSE>.stt` | How each hole has been played, and the course's three best scores | Written as a course is played; read when the course is listed |
| `save\game\AutoSave\gameinfo.nmc`, `save\game\__LastSave\gameinfo.nmc` | The engine's own saves, made as a hole starts *(inferred)* | Written in play; nothing in the menus loads one |

All are in the game's folder.

The menu's Settings has the renderer, the display device, the resolution,
and the music and the sound effects, each on or off with a volume. *Apply
Video Settings* changes the display at once. It has no list of keys.

`default.cfg` binds F5 and F6 to `SaveGame` and `LoadGame`. On a hole they
do nothing and write nothing, so a round can't be left and gone on with.

### The two renderers

Settings offers what each `.ren` file calls itself: *DirectX Software
Renderer* (`Soft.ren`) and *Direct3D Renderer* (`d3d.ren`), the one it
starts with. Both draw the menus and the holes at 640 x 480, 800 x 600 and
1024 x 768. The software one doesn't smooth its
textures, and the edges of the sky's box show *(seen, not traced)*.

### A joystick

The engine looks for a joystick once, as it starts. `default.cfg` binds its
two axes, with a dead zone of a tenth. Left and right turn the aim; pulled
back, it changes the view as V does. Pushed forward it's `BallCam`, which
does nothing seen, nor does B, its key. No button is bound, so without
Reluva's Game Controls the putt needs the keyboard or the mouse.

### Keys bound by letter

`default.cfg` names most keys by number, but these by letter, which has to
be the name DirectInput gives the key: V (`CourseCam`), B, C
(`CycleBallStart`, another tee), R (`RestartHole`, the ball back on the tee
with no strokes), M (`Mulligan`), Q (`Quit`, which ends the program at once),
and some left from development, such as W (`NoClip`). The game's
instructions give only V and C.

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
- **A flipping chain's length.** The screen's surface has to say how many
  buffers are behind it ([the panels](#the-panels)).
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

With the main thread's clock put forward whenever a loader is between the
two, a hole's load stops there within its first requests.

The loaders run at the lowest priority there is, -15 (0x1cde893).

### A ball held at a corner

A ball that goes into a corner of a wall, such as the point of the wedge on
Wood Ridge A's eighth hole, can stay there for good. It stands still, the
game takes it for still rolling, and the putt never ends. It's a fault of
the engine's own *(inferred)*, not yet seen on Windows:

- An object that has moved into a corner is pushed back along its way, one
  unit at a time, until it's free (0x1cb91e3). After five tries it's put back
  where the frame began (0x1cb9251, 0x1cb9266).
- Nothing is told to the game, so the ball keeps its speed, tries the same
  move the next frame, and fails the same way.
- A putt's ball starts at about 1000 units a second and moves 11 units a
  frame at the wedge, at 60 frames a second. More than five of them can be
  inside it. At a higher frame rate it moves less in each, and is held less
  often.
- A putt counts as over once the ball's speed is 25 or less, or 5 on a slope
  (0x10056bbc to 0x10056c03 in `object.lto`). A ball held is far above both.

It takes a putt nearly straight at the point. On that hole, a putt from the
tee that the player hasn't turned is one.

### A ball that bounces for ever

On level ground a ball can bounce in one place without end, if frames are
long enough. The engine moves it a whole frame at a time, so it meets the
ground faster than a real fall would bring it there, and the bounce gives
back what the last one lost *(inferred)*. Hard putts from the tee did so on
Jurassic Gardens' seventh hole and Pirate Island's fourth, at 9 frames a
second. At 12 to 47 frames a second, and at 60, the same putts came to rest.

### The stroke limit

A hole ends for a player after eight strokes, with *STROKE LIMIT REACHED*
*(confirmed)*. A ball out of bounds costs a stroke too.

### Quitting

`WM_SYSCOMMAND` with `SC_CLOSE` ends the program as its menu's Quit does:
it sets the flag its loop looks at (0x1ca7178), and `autoexec.cfg` is
written on the way out.

## In Reluva

- **The folder** is `C:\MiniGolf`, with the saves folder over it: what the
  game writes goes there, and is read from there first.
- **The display** offers three sizes, 640 x 480, 800 x 600 and 1024 x 768,
  each in 16 and 32 bits.
- **A controller** is the game's joystick, by its left stick, unless *Game
  Controller* is off. Without one connected the joystick is there and
  still, so one connected later works.
- **Loaders come first.** A thread the program asks to be idle gets a
  priority above the main thread's instead (`Win32Process::threadPriority`).
  A loader then can't be interrupted by the main thread between its reply
  and the end of its request, so none is lost.
- **A corner lets go.** The engine gets 64 tries, not five, to push an object
  off a corner. The two numbers are changed in memory as `client.exe` loads,
  if the instructions there are the ones expected. Only an object the engine
  had given up on moves otherwise than it did.
- **Sixty frames a second.** The host holds each flip until the next is due,
  as waiting for the display's blank does. The other threads, the sound's
  among them, run meanwhile.
- **Input** is given at each frame, one change of a key or button to a frame,
  so that a press and its release are both seen. The mouse gives its
  movement only.
- **Pausing,** by Pause/Break or by leaving the window, holds all the program's
  threads, its clock and its sound. It goes on from the same place, a putt's
  meter halfway too.
- **No other frame rate is offered.** What a frame's length changes is how a
  ball meets a wall ([above](#a-ball-held-at-a-corner)).
- **Leaving** asks the program to quit, and stops it if it hasn't in three
  seconds.

## Sources and checks

- **Where the facts come from:** `MiniGolf.exe` and `client.exe` at the
  addresses given; the files the program opened, the libraries it loaded
  and the calls it made as it ran.
- **How it was checked:** by the pictures it drew. The nine holes of Wood
  Ridge A were played for two players from the menu to the last score card,
  twice, with the same saves folder. It drew 60 frames a second, with no
  gap longer than 1.6 seconds, which is a load. The course was ticked in
  the menu of a new start after. The panels are the same from frame to
  frame.
- **Every hole:** all 162 in Practice, and nine each of Random and Hardest,
  by their pictures; each of the 18 courses and the two special ones played
  from the menu to its last score card by a script of putts
  ([TESTING.md](../TESTING.md#the-game-files-test)).
- **A cup opening:** with the others of Bronze's courses marked as finished in
  `game.cfg`, Silver stayed locked until Wood Ridge A's last score card, and
  was open after it ([what opens a cup](../formats/cfg.md#what-opens-a-cup-or-a-course)).
- **The ball that bounces for ever:** the two putts on clocks that gave frames
  of 21 to 110 ms, and at 60 frames a second; a trace of 24 frames of each,
  with the ball rising and falling on one spot.
- **Settings and saves:** the volumes, the music switched off, each size and
  the software renderer set in the menu, and found so by a new start.
- **The joystick and the keys by letter:** a hole turned and its view changed
  by the left stick; V, C, R and Q pressed on a hole.
- **Pausing:** in `reluva` on a virtual display, with a key held, with a putt's
  meter running and with a ball in the air. The picture stayed the same to
  the pixel and the sound silent; the game was also left while paused.
- **The lost request:** the first three holes of a course loaded with the
  main thread's clock put 3 ms forward whenever a loader was between its
  reply and the end of its request. With the priority the program asks
  for, both of two runs stopped at a load; with Reluva's, both went on.
- **The ball at the corner:** a trace of one frame with the ball held, which
  shows the five tries and the ball put back. Of 62 putts sent straight at
  the wedge, at 820 to 1000 units a second, 11 were held; with 64 tries, none
  of 41.

### Beside the original

A recording of the original on Windows, at 60 pictures a second with its
sound: "Mini Golf Master 2 | Returned in 805 Days!" (YouTube
`KZuBSwZHCJE`), 48 minutes, with holes of eight courses. The player is an
Amateur, on an Nvidia GeForce GTX 1650 at 1280 x 1024, in a window.

Hollyhill A's first hole was played in Reluva as in the recording (4:42 and
5:05), from the tee with the aim untouched, at 60 frames a second:

| What | Recording | Reluva |
|---|---|---|
| The power meter's run, from the first press to the second | About 0.7 and 0.8 s | The same curve, its speed within half a percent |
| The ball, by the view that follows it, at the nearest power | 1.00 s, 2.00 s after the putt | The same view at 0.95 s, 1.94 s, and in the hole as well |
| From the putt's sound to the cheer | 2.28 s | 2.20 s |
| The music of the menu and of the course | | The same samples at the same speed, over 7 and 5 seconds |
| The music and the effects, both volumes set as the player had them | | Each about as loud against the other, within 2 dB |

The power was not quite the same, as it goes by whole frames, so the last
hundredths of the ball's times mean nothing.

The pictures of nine holes from their tees, the panels, Course Selection,
the Hall of Fame and the Settings are as in Reluva. At that size the hole's
view is drawn too low in height and too far right: a strip of the last
screen shows under it. Reluva doesn't offer that size.

## Open questions

- **Nobody has listened to the sound.** It was only measured.
- **What `gameinfo.nmc` holds.**

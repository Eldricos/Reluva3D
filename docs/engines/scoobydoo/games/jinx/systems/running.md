# Scooby-Doo! Jinx at the Sphinx: running the game's own program

> **Status:** partial · **Code:** `src/engines/scoobydoo/host/game_process.cpp`, `src/engines/scoobydoo/host/player.cpp`, `src/engines/scoobydoo/tools/run.cpp`, `src/engines/scoobydoo/tools/play.cpp`, `src/emulation/x86/mciwnd.cpp` · **Checked against:** runs of `Scooby.exe` in the x86 interpreter, and its code · **Confidence:** from the code unless marked

## Overview

Phase 4 of the [plan](../PLAN.md): `Scooby.exe` runs in Reluva's x86
interpreter, with Windows stood in for (see the
[Windows stand-ins](../../../../../common/x86/windows.md)), the way LEGO
Island and Ultimate Yahtzee run. This page says what the program does as
it starts, and how far it gets.

## How it works

### Threads and windows

The main thread makes the frame window, *Scooby Doo* (class
`AFDefaultWindowClass`, a 640 by 480 pop-up). It then starts a second
thread and waits on it. The second thread makes the stage, a child
window of class `MMStageControlClass` that covers the frame. It runs the
game's message loop at 0x420e60, which never waits:

- it calls `PeekMessageA` and handles the message it finds;
- when there is none, it calls the idle handler at 0x4110e0, which moves
  the game on.

Each window keeps its object in a property (`SetPropA`), named by an
atom from `GlobalAddAtomA`. The procedure reads it back with `GetPropA`
on each message.

Windows gives each thread a message queue of its own. The frame's
messages go to the main thread, and the stage's to the second, which
shares the main thread's input (`GetWindowThreadProcessId`,
`AttachThreadInput`). A host that gave both threads one queue would let
the main thread take the stage's `WM_PAINT`. That is what went wrong in
the first runs.

### Finding the CD and the files

- **The CD.** The program lists the drives (`GetLogicalDriveStringsA`,
  `GetDriveTypeA`, `GetVolumeInformationA`). It compares each drive's
  label with string 475, `JINX`, by `lstrcmpiA` at 0x42abcc, so a CD
  must have that label, as a run's calls show *(confirmed)*.
- **The search.** Each resource file is looked for in a list of folders,
  the install's first, then the CD's (0x421e80). A file is found if
  `GetFileAttributesA` says it is there and isn't a folder (0x429a60).
- **The order.** The program opens `Mummy.MMS`, `Mummy.MMP`, `Hd.mmp`,
  `Mummy.MMA`, `Hd.mma` and `Mummy.MMF` in turn. Then it looks for each
  of the films' files, `Mummy_01.MMF` and on (0x421b98).
- **A missing file is fatal.** For one that isn't there, the program
  reports error 0x1a, "Cannot find film resource file '%s'", and stops.
  The error routine at 0x404860 records the error and always returns 0,
  so there is no retry: in a run, the program shows a message box and
  exits with code 1 *(confirmed)*.

### The resource files' time stamps

A resource file is accepted only if it was made for this program. The
check is at 0x4241c0, called from 0x417e61:

- It makes a key from the file's kind and the number at the header's
  0x18, as `MM_TIMESTAMP_<kind>_<number in 4 hex digits>`.
- It looks the key up in a table at 0x4a5848.
- If the key is there, one of the header's two values at 0x1a and 0x1e
  must equal the table's. Otherwise the error is "Bad time stamp for
  ... resource file" (base + 5).

The table, which every file of the CD and the install matches:

| Key | Value | File |
|---|---|---|
| `MM_TIMESTAMP_MMP_0000` | 0x2e24a214 | `Mummy.MMP` |
| `MM_TIMESTAMP_MMP_2710` | 0x2e0f2ac1 | `HD.MMP` |
| `MM_TIMESTAMP_MMA_0000` | 0x2e1ce8ac | `Mummy.MMA` |
| `MM_TIMESTAMP_MMA_2710` | 0x2e0e96a8 | `HD.MMA` (its second value) |
| `MM_TIMESTAMP_MMF_0000` | 0x2e170bfb | `Mummy_HD.MMF` |
| `MM_TIMESTAMP_MMF_03E8` | 0x2e16da43 | `Mummy_01.MMF`, numbered from 1000 |
| `MM_TIMESTAMP_MMF_07D0` | 0x2e24b282 | `Mummy_02.MMF` |
| `MM_TIMESTAMP_MMF_0BB8` | 0x2e1705e1 | `Mummy.MMF` |
| `MM_TIMESTAMP_MMS_0000` | 0xae24fdb6 | `Mummy.mms` (its second value) |

So the game has a fourth film file, `Mummy_01.MMF`, with the films
numbered 1000 and up, on the CD (see [game-files.md](game-files.md)).

### Starting up

The application object keeps a start-up state at +0x38. It is set to 1
when the object is made (0x41f5f4). The handler at 0x4203c0 moves it to
2, and the idle handler does nothing until it moves on. It moves to 3
only in the stage's `WM_PAINT` handler, after `EndPaint` (0x420a2a). So
the game waits for its first paint, which Windows sends when a window is
first shown.

After that, the program:

- asks for 640 by 480 at 32 bits a pixel, full screen
  (`ChangeDisplaySettingsA` with `CDS_FULLSCREEN`, from 0x428930), as
  a run shows *(confirmed)*;
- draws into an off-screen DIB section, then onto the stage;
- registers `MCIWnd`'s window class, for the publishers' and developer's
  logos, which are AVI films. `TLClogo.AVI` and `IBSlogo.avi` are
  Microsoft Video 1 (`CRAM`) and `WBlogo.AVI` is Cinepak, all 640 by 480,
  by their headers *(confirmed)*.

### The logos

Each logo plays in a child window of class `MCIWndClass`, made at
0x442006 with style 0x40000002 (`WS_CHILD` and `MCIWNDF_NOPLAYBAR`) at
`CW_USEDEFAULT`'s size. The program drives it by messages:

- `MCIWNDM_OPEN` (0x499) with the file's name; 0 means it opened;
- `MCI_PLAY` (0x806), and then `ShowWindow` to show it;
- while it plays, `MCIWNDM_GETEND` (0x469) and `MCIWNDM_GETPOSITION`
  (0x466), compared at 0x442341 to 0x44235b, until the position reaches
  the end;
- to skip one, `MCI_SEEK` (0x807) to `MCIWND_END` (-2) and `MCI_PAUSE`
  (0x809);
- then `MCI_CLOSE` (0x804) and `DestroyWindow`.

In a run, it plays the Learning Company's, Warner Bros.' and
ImageBuilder's in turn, then the title *(confirmed)*.

## In Reluva

`scoobydoo::GameProcess` sets the process up:

- the game's folder as drive C:, with the program in its root, and what
  it writes kept in a save folder of its own;
- the import's `cd/` as drive D:, a CD-ROM labelled `JINX`;
- threads on host threads of their own (`useHostThreads`), each with its
  own message queue;
- a window painted when it is first shown (`paintOnShow`);
- DirectSound;
- [MCIWnd](../../../../../common/x86/mciwnd.md), for the logos, with the
  [Microsoft Video 1](../../../../../common/video/msvideo1.md) decoder.

The game's controls are the pointer, its button and Escape, and the
player can bind each to any key, mouse button or controller input in
the launcher's Game Controls (`scoobydoo::Controls`). They are the only
ones: the program keeps the state of all three mouse buttons (0x431610),
but nothing found acts on any but the left, and of its keys only Escape
makes a command anything takes, its command 5
([screens.md](screens.md#the-escape-key)). By default the mouse and
Escape work as they do in the original, a controller's left stick or
pad moves the pointer, its bottom button clicks and its right button is
Escape. Bound elsewhere, the mouse's button and the Escape key do
nothing more, and a key bound to an action isn't typed. The mouse's own
movement always moves the pointer, and every other key goes to the game
as it is, so names are typed as before. A pointer moved by keys or a
controller doesn't move the system's, which shows only where the game
draws none of its own. Joystick events reach the controls as the system
gives them, uncalibrated, so the engine says they are raw
(`joystickEventMode`), and Game Controls can tell when two bindings are
the same input.

When the launcher pauses, as the window loses focus, the engine holds
the program too (`Player::suspend`, by the launcher's pause handshake).
Its threads stop at their next change-over, and the clock its
`timeGetTime`, timers and films go by stops with them, so nothing in the
game moves on while it's away. Any button or key still held is let go
first, as its release during the pause never reaches the game. In a run
of the logos, it drew 26 frames in 3 seconds, none in a 5-second pause,
and 30 in 3 seconds after. Started by `reluva` on a virtual display, with
the window's focus taken away for 20 seconds during ImageBuilder's logo,
the window said *Paused (focus lost)* and showed the logo dimmed on one
frame. With the focus back, the logo went on from that frame, and the
Sign In screen came 20 seconds later than it would have. Pause/Break
isn't offered yet: its sound, and quitting while paused, haven't been
tried.

`reluva-tool scoobydoo run <game folder>` runs it. It lists what nothing
stands in for yet and reports the program's message boxes. `-files` lists
the files opened, `-log` the stand-ins called, and `-shots <folder>`
saves the frames drawn on the window. When the run fails, it says where,
which stand-ins were called last, and what each thread is doing.
`-cpu <id>`, `-mhz <n>`, `-windows <id>` and `-ram <id>` tell it of another machine,
as the launcher's settings do ([below](#playing-it)), in `play` too.

Every function the program imports has a stand-in. With the CD's files,
the run gets through start-up and plays the three logos. It then draws
the title, with the gang running across it, and the Sign In screen,
where it waits for a name. 30 billion instructions take about two
minutes. Without `Mummy_01.MMF`, it stops at the missing film file; an
empty one, made with no films and the program's own time stamp, gets
it as far as with the real one.

### Playing it

`scoobydoo::Player` is what the engine plays it with. The program runs
on a thread of its own, as its message loop never hands back control.

- **The picture.** Each window draws into a surface of its own. Each
  time one is drawn on, the player puts the picture together again:
  every window shown, at its place in the frame window's client area,
  parents under their children. The frame window fills the 640 by 480
  screen the program asks for.
- **Input.** The engine queues the mouse and keys; the player hands them
  to the program (`mouseMoveTo`, `mouseButton`, `key`) when it next looks
  for a message and finds none, and after each drawing. It hands over one
  press or release at a time. The next waits until the stage's thread
  has found no message, and then 100 of the program's milliseconds more,
  so that the game has read the last one
  ([below](#how-the-game-reads-the-mouse)).
- **Sound.** DirectSound's output and MCIWnd's films go to the engine's
  mixer.
- **The pointer.** The program draws its own, and sets no Windows
  cursor while it does (the toolbar, below). So the engine hides the
  host's pointer while the program's cursor is none, and shows it when
  the program sets one. The player keeps the cursor `SetCursor` was
  last given, as the resource number `LoadCursorA` was given, and
  passes moves on with the `WM_SETCURSOR` Windows sends first.
- **Settings.** The launcher's *Culprit* is given to the program as
  `Scooby.ini`'s, and in developer builds *Developer: Start At* as its
  starting scene ([below](#scoobyini-and-the-sound-screen)). The
  volumes are the game's own Sound screen's, kept with each player.
- **The machine.** The launcher's *Processor*, *Processor Clock (MHz)*,
  *Windows Version*, *Memory*, *Graphics Card* and *Card's Video Filter* (`cpu`, `cpu_mhz`, `windows_version`,
  `memory`, `graphics_card`, `card_video_filter`, `voodoo_device` and `sound_card`) are what the program is told it runs on: a
  [processor profile](../../../../../common/x86/cpu-profiles.md), the
  clock in whole MHz, 1 to 4000, a
  [release of Windows](../../../../../common/x86/windows.md#windows-versions),
  a [graphics card](../../../../../common/x86/directx.md#the-card) for its Direct3D, with its video filter, a [sound card](../../../../../common/x86/dsound.md#the-card) for its DirectSound and a [memory](../../../../../common/x86/windows.md#memory-under-a-profile),
  with which the process has 2 GB rather than its usual 256 MB,
  given to the process as `GameProcess` makes it, before the program
  loads. Unset, it's told Reluva's usual: a processor of no profile at
  1000 MHz, Windows XP's numbers and 256 MB. Its `RDTSC` counts by the
  process's clock (`timeStampFromClock`), so the clock is how fast it
  counts, profile or none. Whether the program reads `RDTSC`, `CPUID`,
  the registry's processor or its Windows version at all hasn't been
  looked into, and it hasn't been played under any but Reluva's usual.
- **Colours.** The program asks for 640 by 480 at 32 bits
  (`ChangeDisplaySettingsA`, 0x428930, with smaller ones after it,
  0x4288b6 to 0x428958), and draws with a palette only when the desktop
  has fewer than 16 bits (`GetDeviceCaps` with `BITSPIXEL`, 0x422419).
  Reluva gives it 32 bits, so no palette is needed *(from the code)*.
- **Its end.** The program's exit code tells nothing: `WinMain` (0x401000)
  returns 1 however it ends (0x401077), and 0 only when another copy is
  running already. What stops it is shown in a message box first, so the
  player reports the last one's text.

`reluva-tool scoobydoo play <game folder>` plays it the same way with no
window: `-move`, `-click`, `-drag`, `-type` and `-key` give input at the
seconds given, `-shot` saves the picture, and it says how loud the sound
got; `-wav` writes the sound to a file; `-ini Key=VALUE` gives a
`Scooby.ini` preference (with `-save`); `-log` writes the files the
program opens and the stand-ins it calls. `-commands` names a file whose
lines, each of the same options, are taken as they are written to it,
their seconds counted from then: for a puzzle laid out differently in
each game, the next move can be chosen from the last shot. A name typed
shows on the Sign In screen, and a letter clicked adds itself. Quit
brings the *Quit?* screen, with Scooby; Yes there ends the game. A click
there has to hold the button a moment: one let go at once does nothing
*(confirmed)*, as the game reads the button only between its frames
([below](#how-the-game-reads-the-mouse)).

`-fixed-clock <instructions per ms>` runs it so that a run repeats
exactly: the program's clock (`timeGetTime`, and the time DirectSound,
MCIWnd and `RDTSC` see) follows the instructions run, plus a millisecond
for each wait with nothing to do, and the threads take turns by
instructions. The date it reads is fixed too, noon on 1 October 2001
with no time zone, as the C runtime's `time` (0x46aa87, from
`GetLocalTime` and `GetSystemTime`) seeds `rand` (0x461fcf)
*(from the code)*. The seconds given to the options are then the
program's, and the input is given on its thread as it takes it. The
sound isn't mixed, as that goes by the host's clock. At 20,000
instructions a millisecond, the Sign In screen is up by 69 s, and 70 s
of the program's take about 9 s *(confirmed)*. Two runs with the same
options give the same pictures and saves *(confirmed)*: the game-files
test plays its runs this way ([TESTING.md](../TESTING.md#the-game-files-test)).
`-commands` can't go with it, as its lines come by the host's clock.
On it, the game's own work takes the program's time: going to a place
can take seconds with nothing new drawn, as the diary closing does
([screens.md](screens.md#sources-and-checks)), so a shot taken soon
after the input can still show the place left.

`-watch <address>`, given as often as needed, prints the registers and
the first three numbers on the stack, with the program's seconds, each
time the instruction at that address (in hex) is about to run: to see
whether the game reaches its own code for an input given. Watching
slows the run.

Play starts a game for the name typed: the difficulty screen, then the
opening film, then Shaggy and Scooby in the desert *(confirmed)*. It
first makes the player's save file, `<name>.sav` (extension at
0x4a6ff8), in the game's folder in My Documents, `The Learning
Company\Jinx At The Sphinx` (0x4a2abc, at 0x403f80). Play's command
(0x44fa60, of the switch at 0x44fa59) calls 0x44ee70, which with no
saved players makes the name's save (0x43cc70) and goes no further if
that fails (0x44ef83). That checks first that the save folder is there
(0x429b00: a name, and `GetFileAttributesA` says folder). The folder
comes from `SHGetFolderPathA` for My Documents, made if it isn't there
(`CSIDL_PERSONAL | CSIDL_FLAG_CREATE`), which the program finds in
`SHFOLDER.DLL` with `LoadLibraryA` and `GetProcAddress` (0x42a550)
rather than importing it *(confirmed)*. Reluva stands in for both; My
Documents is `C:\My Documents`, among the game's saves.

VERSION is another DLL the program names to load by name
([its files](../research/files.md)). A `LoadLibraryA` of it is refused
(126) without a Windows version, as the engine tests' records were made:
VERSION.dll's
[functions](../../../../../common/x86/windows.md#files-versions-versiondll)
are there then only for a program that imports them. Under a version,
it's found, with all its functions
([what GetProcAddress finds](../../../../../common/x86/windows.md#what-getprocaddress-finds)). Whether the program
loads it, and when, hasn't been looked into. Its `.tls` section is, by
its name, static thread-local storage *(inferred)*. Without a Windows
version the process loads with `Loader{}`, which leaves the TLS
directory as the file has it, with no index written, no block made and
no callback run
([the thread's block](../../../../../common/x86/windows.md#the-threads-block-and-static-tls)),
and the engine tests' records are made so; a version's loader reads it.

### How the game reads the mouse

The stage keeps the mouse's state rather than its messages
*(from the code)*:

- **The messages:** the stage's window procedure gives the mouse's
  messages to `LazyPollInputStrategy` (0x431610). That keeps which
  buttons are down, a double click counting as a press (its table at
  0x431690). Its base (0x411240) turns each into a record of the time,
  the place and the buttons, and keeps only the latest (0x411348).
- **The poll:** the idle handler (0x4110e0), run when the loop finds no
  message, reads that record. It does so only while the stage has no
  moment of work waiting (+0x170 is 0x7fffffff) and isn't busy
  (+0x28, +0x38).
- **So** a press and its release taken between two polls leave only
  the release, and the click is lost. On the original's PCs a frame
  took less than a hand holds a button *(inferred)*. Run here, the game can be busy
  for longer than a click. In one run the press and release both
  reached it 0.4 s late, in the same millisecond, and the click was
  lost *(confirmed)*. So the player holds each change back until the
  game can have read the one before ([above](#playing-it)).
- **Scenes** pass clicks on by their state. The normal state takes them
  (0x43e3f0, 0x43e5b0 and 0x43e6b0 in its table at 0x4786a0), and
  `SequencePlayState` (0x4786f0), which plays a sequence, has nothing
  there (0x4043f0). A sequence playing, the gang's idle lines included,
  takes no click *(from the code)*.

### Scooby.ini and the Sound screen

**`Scooby.ini`** is a file of the developers' choices, which the retail
game doesn't come with. The program looks for it beside itself (its
path from `GetModuleFileNameA`, 0x445690), and reads three keys of its
`[Preferences]` section with `GetPrivateProfileStringA` (0x445730),
each value one of the program's own names, matched in a table
(0x445760) *(from the code)*:

- **`Culprit`**, as a new mystery is set up (0x4014da): `SUSPECT_HELMUT`,
  `SUSPECT_STARRY`, `SUSPECT_ISHMAEL`, `SUSPECT_JOSEPH` or
  `SUSPECT_TURNBUCKLES` (0x4a2128). Without it, the culprit is chosen at
  random. With `SUSPECT_JOSEPH`, two new games both had Joseph as their
  culprit *(confirmed)*.
- **`StartingScene`**, as the program starts (0x40261a): one of the
  scenes' names ([formats/sav.md](../formats/sav.md#the-scenes-numbers)),
  where it starts instead of its logos. With `SCENE_SOUND_OPTIONS` it
  started on the Sound screen, and with `SCENE_SIGN_IN` on the Sign In
  screen within 10 s *(confirmed)*.
- **`StartingLevel`**, as the program starts (0x4026ce):
  `LEVEL_SPOOKY`, `LEVEL_SPOOKIER` or `LEVEL_SPOOKTACULAR` (0x4a2590),
  the level before one is chosen *(from the code)*.

A missing key reads as `INVALID` (0x4a2274) and sets nothing. The
engine writes the file into the save folder's `C:\` when a setting
asks for one, and takes it away when none does.

**The Sound screen**, from the Main Menu's *Sound*, has three sliders:
Music, Sound Effects and Dialog. They set the player's
variables 4, 6 and 5, from 0 to 1,024, kept in the player's save
([formats/sav.md](../formats/sav.md#the-variables)); a new player starts
with Music at 921 and the others at 1,024. A film's sound tracks take them
as it starts: its first two Dialog, the third Sound Effects, the rest
Music (0x434f40, 0x440ffe) *(from the code)*. They reach DirectSound as `SetVolume`, in
hundredths of a decibel: Music's 921 as -152, and Dialog at 419 as
-1,289, which both fit about 3,333 × log₁₀(*v* / 1,024) *(inferred)*.
Its jar at the top right goes back to the Main Menu; Escape does
nothing there *(confirmed)*.

### The first scene, and a game saved and loaded

All *(confirmed)* by runs of `play`, from screenshots; none of it read
in the code yet.

- **The opening film** takes about two and a half minutes. Escape skips
  it to the first scene, the gang's camp by the pyramids.
- **The pointer** is the game's own, drawn into the picture: an arrow,
  and a pointing hand over what can be clicked. In the camp those are
  the gang (Fred, Daphne, Scooby), the market's tents on the left, the
  hut, the Sphinx and the scene's left edge.
- **Clicking one of the gang** changes their pose, by the pictures a
  line of talk; the sound wasn't listened to.
- **Things picked up** go into the toolbar along the bottom. The
  toolbar holds Main Menu, Scooby, the Scooby Snacks with their count,
  the Wanted poster, five fingerprint slots, what is carried, and the
  Mystery Machine. The van shows and hides the toolbar, and the toolbar
  comes up by itself when something is picked up. The green statue by
  the fallen stone in the camp is picked up with one click, and the
  Scooby Snacks count goes to 1.
- **The tents** lead to the market: a short scene with the gang, then
  the street with the *Papyrus Pizza* shop.
- **The market** has a hand over the fruit stall, the pizza shop's door
  and sign, the purple tent and its goods, the stairs on the right, and
  the gang. The stairs lead back to the camp.
  - **Papyrus Pizza:** a scene with Velma, then the inside, with its
    counter and jukebox. The door on the right leads back to the
    market. Scooby and Shaggy have the hand.
  - **The tent:** a vendor's tent with Fred and Daphne, and a *Rug
    Room* sign that isn't a hotspot. The bottom edge leads back out.
  - **The fruit stall** starts a game of catching. Scooby, dressed as
    a vendor, carries a basket on his head and follows the pointer
    from side to side. Crows on the awning and the tents throw fruit.
    The Scooby Snacks count shows on a sign on the left, and it went
    up by one in a run. The jar with a "?" at the top right left the
    game, back to the market. Left alone for a minute, the game was
    still going; it lasts longer than that
    ([the fruit stall's game](#the-fruit-stalls-game)).
- **Main Menu** in the toolbar brings a scroll with *New Mystery* and
  *Sound*, and jars for Quit and Play. Quit there brings the *Quit?*
  screen.
- **The save** is made, 311 bytes, when the difficulty is chosen. It is
  written again when the game is quit, 315 bytes after picking up the
  statue. Between two new games, the fields set when the difficulty was
  chosen differ: the culprit and the clues are chosen at random then
  ([Scooby.ini](#scoobyini-and-the-sound-screen)). The fields are in
  [formats/sav.md](../formats/sav.md).
- **Loading a game.** When started again, the Sign In screen lists the
  saved player. Picking the name and pressing Play goes straight to the
  camp, with no film. The statue isn't on the ground any more, and the
  toolbar has it, with one Scooby Snack.

### Where the camp leads, and the Scooby Snack

The script file, `Mummy.mms`, names each place and the scenes that go
between them, as text *(confirmed)*. Its contents aren't decoded yet,
so the names are all that's known of it. The camp is `GameCenter`, with
ways to `Town` (the market), `Sphinx` and `PyramidCenter`. The market
is `TownCenter`, with ways to `FoodFight` (the fruit stall), `Pizzeria`,
`RugBooth` (the tent, without its vendor, Joseph, so far) and back to
the camp. Further on are the Sphinx's front and rear, a boat dock, the
pyramid's entrance, inside and chambers, a dig site, and a puzzle at a
door in the Sphinx (`SphinxDoorPuzzle`, with hieroglyphs and a Rosetta
stone). The statue is the jade ushabti (`GCLogicGrabJadeUshabti`).

The gang's lines below were heard by recording the sound with `-wav`
and running a speech-to-text program on it; the rest is from runs and
from `Scooby.exe`'s code, at the addresses given *(confirmed)*.

- **Clicking the Sphinx** (or the hut, or the pyramid) in the camp:
  Shaggy won't go ("I'm not going over there!"), Velma asks "Would you
  do it for a Scooby Snack?", one of them answers "I think we have one
  left", and the toolbar comes up. Every 30 seconds after, "I think we
  have one left" again.
- **Giving the Snack** is two clicks: the Scooby Snacks box in the
  toolbar, then Shaggy or Scooby. Clicking the Sphinx again then takes
  the gang there. Dragging the box onto them does nothing: the Snack
  goes on the second click, not where the button is let go.
- **In the code.** The toolbar's buttons are cases of one handler
  (0x43e820). The Snacks box's (0x43e856) goes on only if there is a
  Snack (0x4382e0, the count kept by the stage), and puts the scene into
  a `ScoobySnackState`, made with the scene (0x43f9c0) and kept in it.
  Entering that state (0x43fa10) sets the pointer to number 0x96
  (0x43cb00), the carried Snack *(inferred)*. Its click handler
  (0x43fa70) takes only characters 1 and 4, Scooby and Shaggy by the
  runs. It calls 0x438120 on the one clicked, with 0xc7, then the
  scene's own handler for the Snack (the camp's, 0x44dec0), which sets
  game flag 5 (0x44dece, the game's state from 0x401cf0) and takes one Snack off the count (0x438260).
  After that it looks for a rule of the scene's for the event (0x437510
  with 4 and 3), and goes back to the toolbar's state (0x43fb91). The
  camp has one rule, for its statue *(inferred)*, so nothing more
  happens at once; the next click on the Sphinx is let through.
- **The game's windows.** It has one window for the scene and the
  toolbar both (`MMStageControlClass`), which takes the mouse capture
  while a button is down and lets it go when none is (0x4214b9,
  0x4214ac), and every half second asks which window the pointer is
  over (0x421440).
- **The pointer** is the game's own, over the toolbar as over the
  scene: a hand there, and the carried Snack (pointer 0x96, the 32 by 32
  picture `ToolbarSSsnack_0001.PICT` in `HD.MMP`) once the Snacks box
  is clicked *(confirmed)*. The stage answers `WM_SETCURSOR` with
  `SetCursor` of the cursor it keeps (0x421539), and in the runs that is
  always none, from there and from 0x42132b, so Windows' pointer is
  hidden wherever the game's is *(confirmed)*.

### The Sphinx

From the runs and their sound *(confirmed)*:

- **Arriving:** "Like, that big ol' sphinx sure is creepy!" Velma: "It's
  a sphinx! Half man, half lion. Scholars say it's the image of the
  ancient Pharaoh Khafra." The pointer is a hand pointing sideways
  where there's a way out, and an open hand over what can be clicked.
- **The face:** "I don't want to get caught by old Bandage Face. Let's
  get outta here!"
- **Left, the Sphinx's rear,** below.
- **Right, the boat dock:** a boat with an *Out to Lunch* sign. "There's
  nothing here. Let's keep moving. We've got to find Velma's cousin."
- **The save** made at the Sphinx brings the game back there. Between
  that save and the one made in the camp, byte 115 went from 1 to 0 and
  byte 123 from 12 to 34: the Snacks and the scene, variables 0 and 2
  ([formats/sav.md](../formats/sav.md#the-variables)).
- **Quitting at the Sphinx** once stopped the program with the C
  runtime's message *R6025 – pure virtual function call* (from 0x469d55),
  after the save was written. Six more runs of the same inputs quit
  cleanly. It came once more on quitting in the market, again after the
  save. The fault was the host's, in how it passed a message between
  the program's threads
  ([below](#quitting-and-the-stages-thread)) *(inferred)*.

### The Sphinx's rear, and the mini computer

From the runs, their sound and the script's names *(confirmed)*:

- **Arriving:** the tracks "lead right into the back of the Sphinx. The
  tracks just disappear into the wall. There must be an opening of some
  kind." A woman scolds them ("What are you doing? Leave that alone."),
  then sees the tracks: "Great galaxies! You are right!" She is Starry
  Skies, "UFO investigator extraordinaire", searching for the mummy
  too, and asks for help with her mini computer first.
- **The mini computer** is a game of putting eight landmarks in order,
  tallest first. One is shown at a time, with its name and height, and
  the arrows beside it go through them. A click picks the one shown up
  and a click on one of the eight boxes below puts it there; one in a
  box is picked up again the same way. *Test Data* checks the order.
  Its pointer is the scene's own hand, drawn.
- **Which landmarks** changes from game to game, as does the first one
  shown. Two games had the Pyramid of the Magician (39 m), Borobudur
  (32), the Great Temple of Tenochtitlan (30), the Pyramid of Kukulkan
  (24), "Abut Simbel" (21, so spelled), the Great Sphinx (20),
  Stonehenge (18), an obelisk (12), the Moai of Easter Island (10) and
  the Great Wall of China (8). The script has ten for each level
  (`landmarkPictureSpooky01` to `10`, and the same for *Spookier* and
  *Spooktacular*), and a game shows eight of its level's ten: two games
  at *Spookier*, ours and a recording's, showed eight each, the ten
  between them ([below](#compared-with-a-recording)) *(confirmed)*.
- **Solved,** Starry says "That's it! You did it!" and gives a clue
  found in the bazaar, a patch: "This patch makes a lovely accessory.
  Who could have dropped it?" The *Suspects and Clues* board comes up,
  with Starry as the first of five suspects and the patch as the first
  of five clues, beside a *Final Clue* post. The jar at its bottom right
  goes back.
- **Back at the rear,** Starry is gone: "we still don't know what those
  symbols mean. There's got to be something around here that could help
  us understand them." Clicking the symbols on the wall does nothing
  more yet; the script's names say a stone is needed
  (`SphinxRearClickWithPoinsettaStone`), and lead from there into the
  Sphinx.
- **The save** made at the rear after the mini computer brings the game
  back there. Against the one made at the front, byte 123 went from 34
  to 33, which fits it holding the place *(guessed)*. Bytes 64, 87, 94,
  264 and 268 went from 0 to 1, and byte 203 from 0 to 2.

### The way to the stone

The stone the symbols need is the Poinsettia Stone
(`invPoinsettiaStone`). By the script's names it is found at the dig
site (`theDigSiteSequenceFindPoinsettiaStone`), which the boat at the
dock goes to (`theBoatTripToDigSite...`). The boat goes once a pulley
is mended at the dock (`theBoatDockClickOnPulleyPuzzle`,
`BDaddHoleHook`, `BDaddHoleRope`), and the trip has its own sequences
for a map taken from the Sphinx or not (`withMapFromSphinx`,
`withoutMapFromSphinx`) *(confirmed, as names; what they do is
inferred)*. In the runs, the dock has nothing to click yet but the way
back, and the boat stays shut, so something else comes first. Played on
from there *(confirmed)*:

- **The fruit stall** gives Scooby Snacks: two runs of its catching
  game, steered by a script that follows what falls, brought the count
  to 5 and to 3. The game ends by itself, back in the market, with
  "Groovy!" and "Well done!" as fruit is caught.
- **The camp's hut** leads to the pyramid, beside a souvenir stall with
  a sale sign. Its doorway, at the right, leads to the pyramid's
  entrance: "My cousin Thelma might be in there. Yes, this is where she
  was supposed to meet us."
- **The entrance** needs two Snacks: "Like there is no way we're going
  in there!" "Would you do it for two Scooby Snacks?" Each is given as
  in the camp; then the door leads in.
- **Inside,** a corridor with two doors and a torch. "Let's split up":
  Fred and Daphne go left, to a store room full of statues. There a
  journal lies on the floor, the *archaeological journal of Thelma
  Dinkley*, which goes into the toolbar ("she was chasing the mummy
  too"), and a map of a dig site is drawn on the wall, "too heavy to
  move". The right door is the King's Chamber, with its sarcophagi, for
  Velma, Shaggy and Scooby.
- **The torch,** clicked, goes out, and Daphne is gone. Fred looks for
  her alone. It burns only while the gang has the camp's statue: on
  entering, `thePIStartUpIfHaveStatueLogic` puts it out when the statue
  isn't in the toolbar (its "hasn't" test, 0x437729). Started in the corridor in a new game, the
  torch was unlit and a click on it did nothing; loaded with the statue,
  it burned *(confirmed)*. The rule that plays its going out,
  `thePIOnClickOnTorch`, tests nothing more *(from the code)*.
- **In the King's Chamber,** with Daphne gone, Helmut Pith, an art historian, asks for
  the green jade ushabti. The statue from the camp, given from the
  toolbar, gets the second clue, a UFO model, and makes him the second
  suspect. Then a sarcophagus moves aside on a staircase, and Helmut is
  gone.
- **The staircase** (clicked where the sarcophagus stood) is a secret
  passage: "We should check out this gloomy secret passage." A chase
  follows ("Zoinks! Look out!"), and Daphne is found again. On the way Scooby
  picks up a medallion, "half of a scarab", which goes into the toolbar
  (`scarabLeftHalf`, by the script's names). The scene then waits with
  a hand pointing left everywhere; a click goes on, a run down a slide
  with "No brakes!", and the whole gang together again in the corridor:
  "we didn't so much find her as... we bumped into each other!"
- **Back in the servants' chamber,** with Daphne, the journal given
  to her from the toolbar is read aloud and shown open: Thelma met "a
  very nice merchant named Joseph", who "keeps popping up and
  disappearing". Clicking Daphne: "According to Thelma's journal, this
  is the servant's chamber."
- **Outside, at the souvenir stall** by the pyramid, Joseph is there: "a purveyor of quality merchandise and quality information". A
  pyramid-shaped lamp on his counter is a flashlight, lent to the gang
  and put in the toolbar. He asks them to visit him in the bazaar, says
  goodbye, and is gone.
- **Joseph waits at the stall** from the start of the game until the
  flashlight is taken: the scene is built with him until flag 86 is set,
  and without him after (0x403a67) *(from the code)*. A new game started
  at the stall had him there *(confirmed)*.
- **Helmut waits for the torch:** the King's Chamber is built in its
  *Daphne lost* form, the one with Helmut, while flag 78 is set
  (0x402c88), and only the torch's going out sets it *(from the code)*.
- **In the market** after that, Joseph is in his rug tent, with small
  talk and jokes; nothing there gave a clue yet. Papyrus Pizza has a
  couple now (the Turnbuckles, by the script's names), with lines of
  their own ("Yep, it's a scorcher", "The old songs remind me of happier
  times") and nothing more yet.
- **Saves** made in the market, the corridor (before and after the
  chase), the King's Chamber, at the souvenir stall and in the pizzeria
  each come back where they were made. Byte 123, the scene, was 21, 16
  and 20 in them, then 13 at the stall and 24 in the pizzeria. With the statue
  given, the save is 311 bytes again.
- **Clicks** in these scenes are sometimes ignored, while the gang is
  idle and talking. The same click a few seconds later works. That's
  the game's way: the idle lines are a sequence, which takes no click
  ([above](#how-the-game-reads-the-mouse)). In the market, 25.3 s after
  the scene's normal state began, it played `theGangGenericTimeoutSequence17`.
  That's two lines, of 4.92 and 6.36 s (414 and 415 in `Mummy.MMA`),
  which held the scene 12.9 s, from 111.7 s to 124.6 s. A click on the
  tent at each second from 112 to 124 s did nothing, even held 3 s;
  at 111 s and 125 s it worked *(confirmed)*. Each line's sound played for its length; the rest was
  the program making each ready, which takes longer on the emulated
  processor than it would have on the original's PCs *(inferred)*.

### The third and fourth clues, and the Sphinx's door

From here the [script](scripts.md) was read for what each place needs
before it was clicked. The names and rectangles below are its own, and
what they mean was inferred from them; what happened was played
*(confirmed)*:

- **Joseph's rug game** is behind the tent's back, a rectangle from
  160 to 225 across and 115 to 325 down (`theRugBoothWithJosephScene`'s
  way to place 23). It is a memory game of twelve rugs, in three rows of
  four, that turn over in pairs. Won, it gives the third clue, a star
  chart signed "S.S.", and Joseph becomes the fourth suspect.
- **The dock** changes after the pyramid (`theBoatDockNoPullyScene`):
  Ishmael Masthead has been pushed into the boat's hold ("some bandagey
  bandit pushed me down that hole"), and the boat, a rectangle from 329
  to 640 across and 253 to 432 down, leads to the pulley puzzle.
- **The pulley puzzle** (`theBoatPuzzleGameScene`) hangs three barrels
  on pulleys against counterweights. Fish are taken from four baskets,
  of a quarter, a half, one and two pounds, a fish at a time, and put in
  the barrels; a click on a barrel takes its last fish back out, and a
  click on its basket puts it back. A barrel sinks when its fish weigh
  as much as its counterweight; with each one that does, Ishmael rises
  in the hold, and when all three do, he climbs out. At the easiest level the script picks
  one of three sets; the one played had counterweights of 2, 6 and 3
  pounds, left to right, and three 1-pound and four 2-pound fish
  (`bpBucketsSpooky02`, `bpFishCountSpooky02`), so every fish is used:
  2; 2, 2, 1 and 1; 2 and 1.
- **Ishmael,** rescued, gives the fourth clue, a luggage tag marked
  "B.T.", found on the quayside, and becomes the fifth suspect. He then
  takes the gang to the dig site for "two pounds fifty".
- **The dig site** has a lump of charcoal at its bottom right (picture
  object 7, at 581, 335), which goes into the toolbar. "I think we
  might need a map." Coming back, Ishmael gives the change, Egyptian
  coins (the `coin`).
- **The napkin** is on the table at the front right of Papyrus Pizza
  (picture object 6, at 520, 380): "I'll take it along… it's bound to
  come in handy." It is the script's `papyrus`.
- **In the servants' chamber,** the charcoal used on the map on the
  wall traces it on the napkin: "It's working! And look! There's some
  writing coming through! The poinsettia stone!" The traced `map` goes
  into the toolbar.
- **At the dig site again,** the map, opened from the toolbar, marks
  one of five flagstones with a cross: the one left of the obelisk, at
  the back. Clicked there: "Okay Scooby, dig up by the rock wall", and
  Scooby digs up the Poinsettia Stone. Which flagstone is marked is one
  of four, drawn as the mystery is set up: `theMapScene` has five large
  maps and the dig site five flagstones, picture objects 23 to 27, but
  the fifth is never marked
  ([formats/sav.md](../formats/sav.md#the-marked-flagstone)) *(from the
  code)*.
- **At the Sphinx's rear,** the stone used on the wall shows a close-up:
  three groups of symbols on the wall above, and the stone below with
  the same three in another order. Pressed in the stone's order, left to
  right (the wall's right group, then its left, then its middle), a door
  opens in the Sphinx's side: "It's some sort of door! And it's
  opening!" By the script, going in needs Scooby Snacks, two at the
  easiest level (`theSphinxRearNeed2ScoobySnacks`, variable 20).
- **The saves** made at the dig site, in the corridor with the map, and
  at the rear with the door open each came back where they were made.
  Byte 123 was 31 at the dig site.

### The fifth clue, the hidden chamber and the finale

The rest was played the same way, the script read first and then
clicked *(confirmed)*:

- **The prize machine** at Papyrus Pizza is behind the exit from 495 to
  561 across and 203 to 308 down (place 26, `theRedemptionGameScene`).
  The coins go in its slot (160, 370), and a light runs round the
  prizes anticlockwise, about 0.13 seconds a bulb. *Stop* (310, 318)
  takes the prize the light stopped at: at the top left corner it is
  the scarab's other half, which joins the first to make the whole
  scarab. By the script the scarab's prize is the one at 250, 118, the
  top left of four (`rgScarab`), and flag 84 is set; the other prizes
  are Scooby Snacks, a cheeseburger, a sandburger and a sand statue.
- **The bottle game** is behind the pizzeria's exit from 324 to 381
  across and 227 to 282 down (place 25, `thePizzeriaFountainScene`).
  The Turnbuckles' anniversary tune is played on six bottles, from 55
  to 575 across at 230 down, and has to be played back on them, all of
  it. At the easiest level it is five notes, bottles 0, 1, 2, 1 and 0
  from the left (`pfSequenceLevel01`); a recording's pitches showed
  each note, about 550, 620 and 657 Hz for the first three. Played
  right, the Turnbuckles give the fifth clue, a bumper sticker reading
  "Honk if you're from Mars", and join the suspects.
- **Scooby Snacks** for the Sphinx's door came from the fruit stall,
  three caught. At the rear the box of Snacks (180, 440 in the toolbar)
  given to Shaggy (525, 320) and to Scooby (300, 390) takes the gang
  through the door (420, 230), into the Sphinx's dark interior.
- **The flashlight** (505, 440 in the toolbar) used on the dark
  (320, 200) lights the way to the hidden chamber
  (`theSphinxHiddenChamberScene`).
- **The whole scarab** (500, 440 in the toolbar) used on the sun carving
  on the chamber's wall (315, 145) frees Thelma, the mummy comes, and
  the final clue, a golden camel statue, goes on the board's *Final
  Clue* post.
- **The finale** (`theFinaleScene`) asks who did it. Four of the five
  clues pointed to Starry Skies: the patch, the UFO model, the star
  chart and the bumper sticker; the luggage tag, "B.T.", to the
  Turnbuckles. Starry (65, 95) was right: "Starry wants to prove the
  existence of alien life", and "I would have gotten away with it, if
  it hadn't been for you meddling kids." The epilogue and the credits
  follow, and the game goes back to its *Sign In* screen. That the
  script says which suspect each clue points to is in
  [the scripts](scripts.md#clues-and-the-finale).
- **The saves** made at the pizzeria with all five clues and in the
  hidden chamber came back where they were made, and the game quit
  from its *Sign In* screen after the credits without an error.

### The prizes after the scarab

Played on from the save made just after the scarab (*Spooky*, the coin
spent, flag 89 set), on the fixed clock *(confirmed)*:

- **No coin is needed again.** The machine came up with its bulbs
  flashing; *Stop* (310, 318) set the light going, and *Stop* again
  stopped it. 28 presses an eighth of a second apart, a lap of the
  light, won three times, each with the light on a corner bulb; the
  others missed, and the machine went on. The scarab's window stayed
  empty, and so did each prize's once won.
- **The Scooby Snacks** drop into the tray, and the toolbar's count
  went from 00 to 06.
- **The cheeseburger** drops into the tray, then the picture cuts to
  the pizzeria, where Shaggy eats it.
- **The sand statue** drops into the tray and crumbles into sand; the
  sandburger's animation does the same (`RGsand`). Neither gives an
  item.
- **All four won** (the Snacks at 105.25 s, the statue at 115.375 s and
  the burger at 125.25 s of the program's, *Stop* first pressed at 100
  s), the empty machine lit every bulb and showed *Coins left* on its
  sign, then the gang were back in the pizzeria, where the machine
  wears an *Out of Order* sign. The save made on quitting had flags 80
  to 83 and 85 set, six Snacks, and the items as before.

So a coin can't be wasted: one pays for every play until all four
prizes are won ([formats/sav.md](../formats/sav.md#the-prizes)).

### The fruit stall's game

`theFoodFightScene` (place 19) and its code, `SceneFoodFight` and its
fruit (`FruitPhysicsAnimation`, 0x44b000 to 0x44dc00), were read, and
the game was played at each level from `StartingScene=SCENE_FOOD_FIGHT`
with Scooby left standing, a picture a second:

- **What scores:** a fruit caught in the basket. Each 20 ms (field 14,
  a `PhysicsThread`) the fruit fall, pulled down by field 13 (1000), and
  one that meets the basket's box (field 15: 5, 10, 60 by 30, from
  Scooby's point) is caught (0x44d33f). Each catch adds one Scooby
  Snack, at most 99, shows the count on the sign (`theCounterPictures`,
  pictures 1166 to 1175), and plays the next of the catch lines, "Well
  done!", "Groovy!", "Very good!", "Grand!", "Great!" and
  "Congratulations!", and of the fruit-in-basket sounds (0x44d450)
  *(from the code)*.
- **What is lost:** nothing. A fruit missed falls and is gone; the
  scene's code sets the Snacks nowhere else, and no line or sound is
  played for a miss *(from the code)*. Shaggy's lines "Zoinks!", "Look
  out!", "Go left!", "Go right!" and "Oh no!" are listed as
  `theRandomSounds`, but no code was found that plays that list
  ([the classes](../formats/mms-classes.md)) *(from the code)*.
- **Who throws:** the crows that fly over the stall
  (`birdLeftAnimationInstance` and `birdRightAnimationInstance`,
  `FFbirds`), one at a time, their flights at least 4, 3 or 2 seconds
  apart by the level (field 18, 0x44c982, 0x44d3d0) *(from the code)*.
  At *Spooktacular*, as at *Spooky* and *Spookier*, they flew over from
  the first seconds and threw fruit over the awning *(confirmed)*.
- **How it ends:** five crows sit on the tents' ropes at the right
  (`theTimerBirds`, at 526 to 606 across, about 122 down). A timer,
  every 10, 7.5 or 5 seconds by the level (field 12, a `TimerThread`),
  sets the first still sitting flying off and, on its next tick, takes
  it from the list; with none left, the gang go back to the market,
  place 21 (field 3) (0x44baec) *(from the code)*: two ticks a crow,
  about 100, 75 or 50 seconds a game. Measured, the crows left at 25, 45, 65, 85 and
  105 s of the program's at *Spooky*, 22, 37, 52, 67 and 82 at
  *Spookier*, and 20, 30, 40, 50 and 60 at *Spooktacular*, and the
  market followed about 14, 12 and 9 seconds after the last
  *(confirmed)*. The jar at the top right leaves sooner; each Snack is
  added as it is caught, so those are kept *(from the code)*.

### At *Spookier*

A second game, played to the end at the middle level, the same way: the
script read first and then clicked. It went as at *Spooky*, but for
these, each played *(confirmed)* unless marked:

- **Choosing it:** *Spookier* is at about 285, 440 on the difficulty
  screen. The save made then gave the mystery: Joseph the culprit,
  picked at random; the paintbrush, the register tape, the NASA patch,
  the hat feather and the snow globe for its clues (variables 9 to 13:
  17, 20, 16, 11, 22); and three Scooby Snacks for the pyramid and three
  for the Sphinx (variables 18 and 20)
  ([formats/sav.md](../formats/sav.md#the-variables)).
- **The mini computer** gave its landmarks in feet: Aya Sofya (184),
  the Leaning Tower of Pisa (180), the Meenakshi Temple (171), the
  Colosseum (158), Himeji Castle (151), the Acropolis (148), the
  "Treasury of Pharoah" (131, so spelled) and Borobudur Temple (105),
  eight for eight boxes. The right arrow (536, 240) goes through them; a
  click on the one shown (314, 190), then on a box (98 + 61 × *n*, 420),
  places it. *Test Data* (80, 355)
  gave the first clue, the paintbrush.
- **The pyramid's entrance** took three Snacks, given in turn to
  Shaggy, Scooby and Shaggy; the fruit stall's game had brought them
  from 0 to 4.
- **The journal,** shown open after Daphne reads it, closes with a
  click outside the book (15, 100).
- **The pyramid's surroundings** (place 14) lead back to the camp along
  their bottom edge, 30 to 478 across and 380 down
  (`thePyramidCenterExits`).
- **Joseph's rug game** has sixteen rugs, four rows of four, at 163,
  255, 351 and 450 across and 64, 164, 262 and 364 down. Won, it gave
  the third clue, the NASA patch.
- **The pulley puzzle** hangs four barrels. The script has three sets
  for the level (`bpBucketsSpookier01` to `03`, with
  `bpFishCountSpookier01` to `03`), and the counterweights are shown in
  the reverse of the script's order: the first set played,
  `bpBucketsSpookier03`'s 4½, 6, 3½ and 5 pounds, was shown 5, 3½, 6
  and 4½ from the left, as *Spooky*'s 3, 6 and 2 had been shown 2, 6
  and 3. Left by the jar and come back to, the puzzle drew another set,
  `Spookier02`: 4½, 9½, 6 and 5 pounds, with two half-pound, six 1-pound
  and nine 2-pound fish, all used: 2, 2 and ½; 2, 2, 2, 2, 1 and ½; 2, 2,
  1 and 1; 2, 1, 1 and 1. A basket takes a click only on one of its
  fish, so as it empties the click has to find one. In the first set,
  with fish put in quickly, the puzzle stopped taking clicks on the
  baskets and barrels; the jar still worked. Ishmael gave the fourth
  clue, the hat feather. Placements had been lost before that. Clicks
  lost to a busy moment, a press and its release seen as one
  ([above](#how-the-game-reads-the-mouse)), would do both *(inferred)*.
  Since the player gives the game one change at a time, fifteen
  placements started in the puzzle (`StartingScene`) all went in, with
  7, 3.5, 2 and 1.5 s between them. Without it, the first was lost in
  each of the three runs tried, at 7, 2 and 1.5 s *(confirmed)*.
- **The map** marked the same flagstone as at *Spooky*, left of the
  obelisk at the back (variable 15 was 0 in both); a recording's game at
  this level had another.
- **The Sphinx's door** has four groups of symbols. The stone's order
  was the wall's third, fourth, first and second, pressed at 413, 533,
  180 and 320 across and about 150 down.
- **The prize machine's light** ran clockwise in this game: up the
  left side, along the top, down the right side and back along the
  bottom, about 0.09 seconds a bulb and 2.3 seconds round. In a
  recording at this level it ran anticlockwise, at the same speed: each
  level's lights animation has a part each way
  ([the scripts](scripts.md#the-prize-machine-and-the-bottle-game)). *Stop*
  pressed as the top bulb of the left side lit gave the scarab's half on
  the first play, and the coins were gone after it. By the code, the
  Scooby Snacks prize adds six Snacks, at most 99 (0x457d1e)
  *(from the code)*.
- **The bottle game** played the script's second tune: bottles 0, 1, 2,
  4, 1, 2 and 0 from the left, clicked back from the script without
  listening, gave the fifth clue, the snow globe.
- **The Sphinx's door** took the three Snacks the same way, given to
  Shaggy, Scooby and Shaggy; a run of the fruit stall's game had brought
  them from 1 to 3.
- **The finale:** the golden camel was the final clue again. Three
  clues pointed to Joseph ([the scripts](scripts.md#clues-and-the-finale)),
  and Joseph (460, 90) was right: he was the mummy. The credits and the
  *Sign In* screen followed, and the game quit from there cleanly. The
  save was gone then: the program deletes it once the final clue is in
  ([formats/sav.md](../formats/sav.md#overview)).
- **Quitting** at the souvenir stall stopped the program with *R6025*
  once more, after the save was written; quitting in the pizzeria and
  at *Sign In* was clean. That was the host's fault too
  ([below](#quitting-and-the-stages-thread)).

### At *Spooktacular*

A third game, at the hardest level, played to the end the same way. It
went as at *Spookier*, but for these, each played *(confirmed)* unless
marked:

- **Choosing it:** *Spooktacular* is at about 510, 435 on the
  difficulty screen. The save made then gave the Turnbuckles as the
  culprit, picked at random; the luggage tag, the fish hook, the
  T-shirt, the tour group's torn tag and an Egyptian figure for its
  clues (variables 9 to 13: 14, 9, 27, 26, 7); four Snacks for the
  pyramid and four for the Sphinx; and no flagstones taken away
  (variables 16 and 17 both 5).
- **The mini computer** gave eight more landmarks in feet: the
  Washington Monument (558), the Great Pyramid of Giza (482), the Bent
  Pyramid (322), the Statue of Liberty (305), the Taj Mahal (240), the
  Leshan Giant Buddha Statue (233), the Pyramid at Meidum (228) and the
  Pyramid of the Sun (217). Solved, it gave the luggage tag.
- **The fruit stall** has crows on its awning at this level, one of
  them flying over: they throw the fruit, as at every level
  ([the fruit stall's game](#the-fruit-stalls-game)). Three runs of the game
  brought the Snacks from 0 to 11, the first only to 3.
- **The pyramid's entrance** took four Snacks, given to Shaggy, Scooby,
  Shaggy and Scooby.
- **Helmut** gave the fish hook for the statue.
- **Joseph's rug game** has twenty rugs, four rows of five, at 127,
  220, 317, 413 and 505 across and 62, 160, 258 and 358 down. Won, it
  gave the T-shirt, reading "We're not in Kansas anymore".
- **The pulley puzzle** hangs five barrels, shown 3, 7½, 2¾, 3 and 5¼
  pounds from the left: `bpBucketsSpooktacular01` reversed, with two
  fish of each of a quarter and a half pound, six of 1 and seven of 2
  (`bpFishCountSpooktacular01`). All were used: 2 and 1; 2, 2, 2, 1 and
  ½; 2, ½ and ¼; 1, 1 and 1; 2, 2, 1 and ¼. Ishmael gave the tour
  group's tag.
- **The map** marked the flagstone at the front right this time, with
  variable 15 at 2: picture object 25, at 412, 257. Daphne stood over
  it; the digging hand showed beside her, at 490, 265, and a click
  there dug up the stone ([formats/sav.md](../formats/sav.md#the-variables)).
- **The Sphinx's door** has five groups of symbols. The stone's order
  was the wall's second, first, fourth, fifth and third, at 207, 87,
  440, 553 and 320 across and about 150 down.
- **The bottle game** played the script's third tune, nine notes:
  bottles 5, 4, 3, 2, 1, 2, 3, 1 and 4 from the left, clicked back from
  the script, gave the Egyptian figure.
- **The prize machine's light** ran anticlockwise, as at *Spooky*,
  but faster: a bulb about every 0.07 seconds and 2 seconds round, as
  its animation's 71 ms a bulb for the 28 bulbs gives. Shots every 20 ms
  of the program's time on a fixed clock showed it go round in 1.98
  seconds, twice. Before the coins go in, its bulbs flash in alternate
  sets, and then the light goes round as it does after them. *Stop*
  pressed 0.04 seconds after the top row's leftmost bulb lit, as the
  light came to the top left corner, gave the scarab's half on the
  first play.
- **The Sphinx's door** took four Snacks, given to Shaggy, Scooby,
  Shaggy and Scooby.
- **The finale:** the golden camel was the final clue again. Three
  clues pointed to the Turnbuckles (the luggage tag, the T-shirt and the
  torn tag), one to Ishmael (the fish hook) and one to Helmut (the
  figure), by the clues' second numbers. The Turnbuckles (235, 90) were
  right: Mr. Turnbuckle was the mummy. The credits and the *Sign In*
  screen followed, the save was gone, and the game quit cleanly.
- **Quitting** at the souvenir stall, after the flashlight, wrote the
  save and then left the *Quit?* screen up: the picture stopped
  changing, *Yes* did nothing, and nothing more came from the program
  until it was stopped. Reloaded, the save came back at the stall.
  Quitting in the pizzeria was clean. The host was at fault here as well
  ([below](#quitting-and-the-stages-thread)).

### The sound, listened to

A person listened to the sound of runs recorded with `-wav`, in
December 2026, and heard nothing wrong *(confirmed)*:

- **The start:** the three logos, the title's music, Sign In's line,
  and a name typed.
- **A new game:** the level screen's lines, the whole opening film,
  and the arrival at the camp.
- **The fruit stall's game,** played with the pointer moving.
- **The bottle game's** tune, and six bottles struck half a second
  apart.
- **The Sound screen:** the music fading as its knob was dragged down,
  and the line and the effect played as Dialog's and Sound Effects'
  knobs were let go, at the middle, the top and the bottom. At the
  middle each was a third as loud as at the top, as the volume's curve
  gives, and at the bottom barely heard.

A few hundred of the runs' samples reach the mixer's limit, where
sounds come together, most of them as the fruit stall's crows call.
They weren't heard as harsh beyond what the crows are.

### Quitting, and the stage's thread

The scene's stage runs on a thread of its own, and quitting stops it
*(from the code)*:

- **The thread:** made at 0x41f649 with the stage (vtable 0x4774d0) and
  started at 0x41fba0. It runs the stage's slot at 0x420110, a loop that
  polls its window's messages (`PeekMessageA` at 0x420e82).
- **The stop:** when the stage's window goes (0x422060, 0x4220b0), 0x41fbb0
  sends that window message 0x8007 until the answer isn't 0. The window
  procedure gives 0x8007 to 0x41fc00, which marks the stage to stop
  (byte +0x20), or answers 0 while it's busy (byte +0x3c). Then 0x405e30
  waits for the thread to end: `MsgWaitForMultipleObjects` on its handle
  for sent messages only (`QS_SENDMESSAGE`), and `PeekMessageA` with
  `PM_NOREMOVE` each time it reports a message.
- **On Windows** a message sent to another thread's window is handled
  by that thread, in its own `PeekMessageA`. So the stage tears itself
  down on its own thread, at a point of its loop's choosing, while the
  main thread waits.

The host differed in two ways, and the runs show what each did:

- **The send:** it ran the window procedure on the sender, the main
  thread. In one run's last calls, the main thread freed the stage's
  objects and its display (`HeapFree`, `ChangeDisplaySettingsA`,
  `DeleteDC`) right after the send. Meanwhile the stage's thread was
  still in its loop, and then failed reading address 4 at 0x40d502. A
  call through an object already torn down gives *R6025* the same way
  *(inferred)*.
- **The wait:** `MsgWaitForMultipleObjects` woke for any queued message,
  even one `PeekMessageA` had already seen and left. So 0x405e30 could
  go round without seeing the thread end.
- **Measured:** 20 quits at the souvenir stall on the real clock, with
  *Yes* at 102 s, gave 3 runs left on the *Quit?* screen and the fault
  at 0x40d502 once. With sends handled on the window's own thread, and
  waits woken only by new messages of the kinds asked for
  ([the host's Windows](../../../../../common/x86/windows.md)), 28 such
  quits all ended cleanly, about 1.7 s after *Yes* *(confirmed)*.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s code at the addresses
  given, read with `reluva-tool pe-disasm`, and runs of it with
  `reluva-tool scoobydoo run` and `play`, watching calls, stores and
  pictures.
- **How it was checked:** each step in a run. The time stamp table was
  checked against the headers of all eight resource files.
- **The machine:** `scoobydoo.unit.machine` checks the launcher's rows,
  the shared ones with the clock's tooltip for a count by the clock, and
  the process unset and set: with no profile, version or loader, then
  the profile, clock, version and its loader asked for, with the
  registry's `~MHz` at the clock asked for. The game under any of them
  hasn't been run.

### Compared with a recording

A walkthrough of the original on Windows, published on YouTube in 19
parts (about 78 minutes, played at *Spookier*), was compared with the
runs above: its frames against Reluva's, and its lines by the same
speech-to-text program. What it shows is *(confirmed)* unless marked.

- **The same:** the camp's picture, the gang's places and the toolbar
  matched Reluva's frame for frame; the lines heard matched those
  above. *Spookier*'s counts were as in [our game](#at-spookier): three
  Snacks for the pyramid ("Would you do it for three Scooby Snacks?"),
  sixteen rugs, four barrels (`bpBucketsSpookier01`, 5½, 8, 7½ and 4
  pounds, shown reversed), four groups of symbols at the Sphinx's door,
  and the bottles' tune 0, 1, 2, 4, 1, 2, 0.
- **The toolbar's slides** took as long as the code's steps say, up and
  down ([scripts](scripts.md#up-and-down)).
- **Another game's mystery:** the Turnbuckles were the culprits. Three
  of the five clues pointed to them (the torn tour-group name tag, the
  Topeka phone book, `topekaPhoneClue`, and the luggage tag), one to
  Starry (the star chart) and one to Helmut (the Egyptian figure), as
  three had in our game at this level. Both Turnbuckles were unmasked
  in bandages, and a sheriff came for them. The map marked the
  flagstone at the back, right of the obelisk: `MapTrace_03`, variable
  15 at 3, picture object 26
  ([formats/sav.md](../formats/sav.md#the-marked-flagstone)). Scooby, sent to dig at
  other flagstones, turned up a bone and a tin can ("Try again. You'll
  get it."). The door's stones were the wall's fourth, second, third
  and first.
- **The mini computer** showed the Pyramid of King Zoser (197 feet),
  Aya Sofya, the Leaning Tower of Pisa, the Meenakshi Temple, the
  Colosseum, a castle at 151, the Pyramid of the Magician (128) and
  Borobudur: with our game's eight, the level's ten. A wrong *Test
  Data* gives "Sorry. That's not it. Try again." and empties the boxes;
  by the code only the wrong ones are emptied and the right ones locked
  (0x452ba5 to 0x452bce), so that run had none right
  ([activities.md](activities.md#the-mini-computer)).
- **The fruit stall** begins with Shaggy and Scooby knocked into the
  fruit, and the crows on the tents' ropes at the right fly over the
  stall, dropping fruit as they go; Scooby catches it in the basket.
- **The prize machine** shows four prizes: the scarab's half (top
  left), the cheeseburger, the Scooby Snacks, and in the fourth window
  the sand statue on the first two visits and the sandburger on the
  third, in the same game. Before the coins its bulbs flash in alternate
  sets, and the light then ran anticlockwise, the other way from our
  game's. *Stop* at the top left corner gave the scarab's half.
- **The order is the player's, within limits.** Joseph was at the
  souvenir stall before the gang went into the pyramid, and lent the
  flashlight then. The first visit inside had neither the torch going
  out nor Helmut: they came on a later visit, after the mini computer.
  That fits the rules above: Joseph is at the stall from the start, and
  the torch burns only once the statue is picked up
  ([above](#the-way-to-the-stone)). The journal was given to
  Velma in the King's Chamber and read aloud there.
- **A wrong item** used, or a puzzle failed, gets "That's not it.
  Let's try again."
- **The Sphinx's front** has a fright of its own: the mummy comes in
  from the right and the gang runs back to the camp
  (`theSphinxFrontSequenceGhostScared`). A scene's fright plays in
  place of a click on what can be clicked, as the town's pharaoh, at 5
  clicks in 101 at *Spooky*, 10 at *Spookier* and 20 at *Spooktacular*
  ([scripts](scripts.md#the-application-and-its-scenes)) *(from the code)*.
- **Fidgets:** one of the gang at a time, all five in turn, 5 seconds
  apart while nobody speaks; none starts during a line or a sequence,
  and they begin again a few seconds after. Who fidgets, and with which
  part, couldn't be told at the video's size for every one; the code
  says how the game picks
  ([scripts](scripts.md#playing-a-scene)).
- **Not seen:** the credits after the finale, which the video cuts.

## Open questions

- Whether the game does anything with the right or middle mouse button,
  whose state it keeps (0x431610); they go to it as they are, and aren't
  among the controls to bind.

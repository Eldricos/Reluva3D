# Battleship: Surface Thunder: running the game's own code

> **Status:** partial · **Code:** `src/engines/surfacethunder/host/game_process.{h,cpp}`, `src/engines/surfacethunder/host/player.{h,cpp}`, `src/engines/surfacethunder/surfacethunder.cpp`, `src/engines/surfacethunder/tools/run.cpp` · **Checked against:** the English 1.0 release running in Reluva · **Confidence:** confirmed unless marked

## Overview

How the game is run: `Battleship2.exe` and the game's own `binkw32.dll`
run in Reluva's x86 interpreter, with Windows, DirectDraw and
DirectSound stood in for, and Direct3D 6 for its 3D ([PLAN.md](../PLAN.md)
says why). This page is
how the process is set up, what the program asks of it, and how far it
gets.

## How it works

### The process

`GameProcess` sets up what setup and the CD would leave on a player's
machine, from one folder an import made
([game-files.md](game-files.md)):

- **Drive C:** is the game folder, the program in its root (`C:\`).
  What the program writes there goes to the save folder, which it reads
  from first; without one it may write nothing.
- **Drive D:** is the same folder, a CD-ROM drive labelled `BATTLESHIP`.
  The program finds the CD by `%c:\Resource\Movies.Mgf`, which the import
  puts there.
- **The registry** holds what setup writes under
  `HKEY_LOCAL_MACHINE\SOFTWARE\Hasbro Interactive\BattleShip SURFACE THUNDER\Setup`:
  `Path` (`C:\`), `LanguageID` (`English`) and `Version` (`1.0`).
- **Threads:** the program's and Bink's each run on a thread of their
  own (`Win32Process::useHostThreads`).
- **Sound:** DirectSound. WINMM's wave output answers as a machine with
  no wave device does: Bink plays the movies' sound through DirectSound.
- **Input:** DirectInput as well as window messages. The program makes
  DirectInput with `CoCreateInstance` (`CLSID_DirectInput`, asking for
  `IDirectInput2A`, at 0x4480fc), not through `DINPUT.dll`, and reads
  the mouse's buttons only from its mouse device's state (0x447c2f into
  0x49b660, read at 0x4475b9). Without DirectInput it falls back to
  `GetCursorPos` for the pointer (0x447c7c) but sees no buttons: the
  menus answer, through messages, but the board ignores every click.
- `binkw32.dll` is loaded first, as the program imports from it, then
  the program.

### What the program does at start

Seen in the stand-ins' log (`-log`) of the 1.0 release:

1. DirectSound: `DirectSoundCreate`, imported by ordinal 1, and the
   card's caps.
2. DirectDraw through COM: `CoCreateInstance` of `CLSID_DirectDraw` for
   `IDirectDraw4`, then `Initialize`, `DirectDrawEnumerateExA` and the
   caps.
3. It tries its 3D device on a second DirectDraw object, made by
   `DirectDrawCreate`: `IDirectDraw4`, `IDirect3D3`, the devices listed,
   a render target and a device made on it (Direct3D 6's
   `IDirect3DDevice3`), its caps and texture formats, a texture loaded,
   and four short scenes whose states `ValidateDevice` is asked about.
   Then it lets that object go, and writes `DisplaySettings.ini` to the
   save folder: `[Renderer] Type = 2`, `RendererID = 1`, `[VideoMode]`
   640×480 at 16 bits, full screen. It tries the device at every start,
   but a file already there is kept, and it draws with the renderer that
   names: `Type = 1` is its own software renderer, drawing through
   DirectDraw alone. *(inferred)*:
   that 2 is Direct3D and the ID the device's place in the list (1 the
   HAL, the second), from what it draws with each; not yet traced in
   the code. Without `IDirect3D3` the program writes `Type = 1`,
   `RendererID = 0`.
4. `CoCreateInstance` of DirectPlay's lobby (`IDirectPlayLobby3A`).
5. Its flipping chain, walked with `EnumAttachedSurfaces`, then the
   intro: Bink plays the Meyer/Glass logo and the opening movie from
   `MOVIES.MGF` while the program waits on the sound buffer's play
   position.

### The music's thread

Each piece of music is streamed by a thread of its own, through a
DirectSound buffer and its position notifications. Read from the
program's code (addresses in `Battleship2.exe` 1.0) and its stand-ins'
log:

- Starting a piece (0x452940) does nothing while one streams. Otherwise
  it waits a quarter of a second (`Sleep(250)`), time for the last
  piece's thread to end *(inferred)*, then starts the thread (at
  0x453270) before it makes the buffer.
- It then asks the buffer for `IDirectSoundNotify`, makes nine
  auto-reset events (eight for offsets through the buffer, the ninth for
  `DSBPN_OFFSETSTOP`), the table at 0x14cdf80, and sets them as the
  buffer's notifications.
- The thread waits on all nine (`WaitForMultipleObjects`, no time-out).
  An offset's event has it fill the part of the buffer behind it; the
  stop's has it close the events, clear the table and end. A failed wait
  has it wait again.
- If the buffer has no `IDirectSoundNotify`, starting gives up, but the
  thread it has started is left waiting on a table of zeros. A wait on
  those never waits, so the thread spins: before Reluva had the
  interface, two such threads (the menu's music and the board's) took
  most of the interpreter's time, and the board ran at 2 frames a second.
  The program never sets the stop event itself: the music stops when the
  buffer does.

### How far it gets

With the shared stand-ins it needed added
([windows.md](../../../common/x86/windows.md),
[directx.md](../../../common/x86/directx.md),
[dsound.md](../../../common/x86/dsound.md)), the 1.0 release, in
`reluva-tool surfacethunder run`:

- plays the intro movies, which Escape skips;
- shows the main menu (Classic Battleship, Arcade Battleship, Options,
  Exit), which answers the mouse; Escape there quits, exit code 1;
- goes through Classic Battleship's menus (local or multiplayer, then
  the players, grid, type and rank) to the board, where the ships are
  placed;
- draws with the renderer it picks, Direct3D 6: the sea's texture, the
  two layers of water scrolling over it (added on, at the vertices'
  alpha), the lit and textured ships and the grids' glow. With
  `Type = 1` in `DisplaySettings.ini` it draws with its own software
  renderer instead;
- plays Classic against the computer to its end, lost and won: shots
  at the target grid land as hits and misses, the computer answers
  each, ships sink, and when one side has lost its fleet the results show (who won, the
  ships each side sank and lost, each side's hit rate) and ask whether
  to play again: Yes starts a new game at the ship-placement board, No
  goes back to Classic's first menu;
- plays Hotseat, two people at one machine (player 2 set to Human on
  the players screen): each places a fleet in turn, then both share one
  view, each fleet hidden, the turns alternating; player 1 fires at the
  upper grid and player 2 at the lower, player 1's own waters. Played to
  "Player 1 wins!";
- pauses on Escape (Exit To Menu, Exit To Windows, Resume Game), and
  Exit To Menu goes back to Classic's first menu.

The fleets are placed at random from the game's random numbers, which
it seeds from the clock: `srand(GetTickCount())` at 0x40b412,
0x40b596 and 0x4394e3, `srand(time(0))` at 0x435e62. On the run command's fixed
clock a run, placements and all, repeats exactly, so one run can show
where a fleet is and the next fire at it; that is how the games above
were won. Once a game is over the loser's ships are all drawn on the
target grid. A cell already fired at doesn't take a second shot: the
turn stays.

Classic has no saving in this release. `classic.kef` binds F6 to "Save
Classic Game", but the program registers no such action: Classic's
actions, with their default keys, are Camera Mode, Rotate Ship, Fire /
Place Ship, Enter Chat Text, Display Chat Window, Pause Menu and Quit
Game (0x414e03 to 0x414eb3), and F6 changes nothing on the board. The
saved games' folder, `SavedGames\*.sav`, is among Arcade's strings.

The pause screen waits, before it is drawn, until every key is let go,
reading the keys with `GetAsyncKeyState` and neither drawing nor
looking for messages meanwhile; input has to reach the program between
frames for it to go on.

The intro, the menus and the board all run at about 30 frames a second
on the machine the runs were measured on, the board's frames about 15
million instructions each. That is the game's own limit: each frame it
waits, reading `GetTickCount`, until 1000 / [0x4769f0] milliseconds
have passed since the last (0x41e1f0 to 0x41e238).

Imported but never called so far: GDI32's `SetPixel`, `GetPixel` and
`SetDIBitsToDevice`, and USER32's `GetClassLongA`. A call to one ends
the run, naming it.

### The run command

`reluva-tool surfacethunder run <game folder>` runs it and reports how
far it gets: the imports nothing stands in for, by DLL, and on a
failure the last stand-ins called and where the program was.

- `-save <folder>`: the save folder.
- `-shots <folder>`, `-every <n>`: every nth frame shown, as a TGA.
- `-until <frame>`, `-limit <instructions>`: when to stop.
- `-click <frame>@<x>,<y>`, `-key <frame>@<name>[,<count>]`: input, at
  a frame. A click is held for one frame; `-press`, `-release` and
  `-move`, with the same arguments, do each part alone. A key (a
  letter, `f1` to `f12`, `alt`, `escape`, `return`, `space` or an
  arrow) is let go after its count of frames, or as long as they'd
  take at 30 a second when no frames come.
- `-fixed-clock <instructions per ms>`: the program's clock counts
  instructions, and each wait with every thread idle a millisecond, so
  a run repeats exactly; 400000 runs the game at about its own speed.
- `-dump <frame>@<address>,<size>,<file>`: the process's memory, from a
  hexadecimal address for a hexadecimal size, written to a file when
  that frame is shown.
- `-args "<arguments>"`: the program's arguments, as `-novideo`.
- `-log`: each stand-in called; `-files`: each file asked for;
  `-calls <n>`: how many of the last calls a failure lists;
  `-memory <MB>`: the process's memory.

## In Reluva

Started from the launcher, the engine plays the game (`Player`):

- The program runs on a thread of its own, as its main loop never hands
  back control. Each frame it shows is handed to the engine, which puts
  it in the window, and the input waiting is passed to it then, when it
  looks for a message and finds none, and at each of the interpreter's
  slices, as the pause screen polls keys without either.
- A key or mouse button let go within 50 ms of being pressed is let go
  50 ms after: the game reads whether each is down once a frame, so a
  quicker tap would be missed.
- No more frames are shown than a 60 Hz display would show.
- The pointer is passed on as its place in the game's picture, with the
  buttons, the wheel and the keys, as window messages and to
  DirectInput's devices. The system's pointer shows while the game
  shows it (`ShowCursor`).
- The sound card's output goes to Reluva's mixer, as effects, at the
  master volume.
- What it writes (`DisplaySettings.ini`, saved games) goes to the
  target's save folder.
- Closing the window, or Ctrl+F5, asks first, as a game in progress
  would be lost. When the game exits, the engine returns.

Checked in a virtual display (December 2026): the intro plays, Escape
skips it, the main menu answers a click, Classic's menus lead to the
battle, a shot lands and the computer answers, and Escape pauses. The
sound hasn't been listened to.

## Sources and checks

- Microsoft's DirectX 6 and Win32 documentation, for what each stand-in
  does.
- The program's imports, read from its PE header; what it calls, from
  the stand-ins' log.
- Runs of the English 1.0 release, imported from its CD, December 2026:
  the frames above were looked at.
- The music's thread: the program's code around it read with
  `reluva-tool pe-disasm`, and the threads it makes and the waits they
  make logged with temporary prints in the stand-ins.

## Open questions

- What `DisplaySettings.ini`'s renderer types and IDs are, read in the
  code; and what the four test scenes at start decide.

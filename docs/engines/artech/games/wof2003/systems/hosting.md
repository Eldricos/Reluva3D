# Wheel of Fortune 2003: running Wheel3.exe in the emulator

> **Status:** partial · **Code:** `src/engines/artech/host/`, `src/engines/artech/tools/run.cpp` · **Checked against:** the English release's `Wheel3.exe` run in Reluva's x86 emulator, its frames looked at, and its code · **Confidence:** seen, not traced unless marked

## Overview

The plan's spike, and then the game played ([PLAN.md](../PLAN.md),
Phases 4 to 6): the game's
own program, as it shipped, run in Reluva's x86 emulator
([docs/common/x86/](../../../../../common/x86/README.md)) on an import of
the CD. It gets through its start-up and the CD's check, shows the
copyright screen, plays its two intro movies (Infogrames', then Artech
Studios') and draws the main menu, at the game's own speed, with its
music. Given clicks and keys by the run tool, it goes on through a
Normal Game's set-up (how many players, the game's length, a player's
name, the place) to the show's opening, Vanna White, and the first
puzzle's board, with her voice. The engine plays it in Reluva's window,
the same program with the window's mouse and keys
([In Reluva](#in-reluva)).

## How it works

### What it uses of Windows

The program draws in 3D, though it imports no Direct3D
([first-survey.md](../research/first-survey.md#the-program)): it asks
`IDirectDraw4` for DirectX 6's `IDirect3D3` (`0x45cf4b`), and draws through
`IDirect3DDevice3`, with `IDirect3DViewport3`, `IDirect3DMaterial3` and
`IDirect3DTexture2`; light states, not DirectX 7's render states, set
the ambient light (`0x44a095`). It keeps the screen's changed parts in
GDI regions (`CreateRectRgn`, `CombineRgn`, `GetRgnBox`, `0x44b28e` on),
intersected with the clip list of a DirectDraw clipper (`0x438522`).

It reads its movies itself: the AVI's chunks with WINMM's `mmio`
functions, then the frames through the Video for Windows codec manager,
`ICLocate` for an Indeo 5 (`IV50`) decompressor (`0x451710`), and
`ICSendMessage` with `ICM_DECOMPRESSEX_QUERY`, `_BEGIN`, `ICM_DECOMPRESSEX`
and `_END` (`0x451ae2`, `0x451878`, `0x452d2d`, `0x453267`), into 16-bit
RGB at the display's bits (`0x4516a1`). Before that it sends Indeo's own
message 0x5001 twice: a 0x2c-byte block, then a 0x70-byte one of
decoding options (`0x451a96`). The first (`0x4518fe` to `0x451a16`)
asks for Intel's options set 4: flags 0x80000006 at 0x14, and 0x8 more
when the game doubles a movie's size (at most half the screen's, a
display that isn't 32-bit, `0x4519c3`); 2 at 0x20, and a 0 or 1 at 0x24
and 0x28 from the caller *(from the code)*. Intel's codec keeps each
field its flag marks (0x10042c90): 0x20 (up to 3), 0x24, and 0x28 (for
version 0x10001 or later). Tried on it as with the second block, 0x20
and 0x24 changed no pixel, nor did the whole block; 0x28 not 0, with
flag 0x8, stretched the colours about 1.39 times around mid-grey, in
brightness and colour alike. In a run to the menu the game sent it
twice, once with 0x8, and 0 at 0x28 both times (*seen*). For a movie with a transparency mask, the
second asks for transparent pixels in pure green, 0x00ff00 (flag 0x200,
set at `0x451a70`). Vanna White's movies have masks, and the game draws
them over the set without the green: inferred to be a colour key, seen
to match the recordings. The block's fields were tried on Intel's own
codec ([indeo5.md](../../../../../common/video/indeo5.md#transparency)),
and Reluva's stand-in paints the mask so. Its sounds go through the audio
compression manager (`acmStreamOpen`, `0x44761d`), for `Vanna.dat`'s
GSM 6.10 voice.

### Its start-up, as run

1. It reads `Path0`, `Path1` and so on from `wheel.ini` beside the
   program (`0x44fad0`), and with none, its own folder.
2. It makes its window, DirectInput's keyboard and mouse, and a thread
   that waits on DirectInput's event.
3. It adds its fonts with `AddFontResourceA`: each from the Windows
   folder's `fonts\`, else from its own folder (`0x444484` to `0x44450b`),
   and without either goes on with no face for it. It looks for the
   faces with `EnumFontFamiliesA`, whose callback only copies a listed
   `LOGFONT` of the face it wants (`0x444600`); its own already names
   the face, at 400 weight, `OUT_TT_PRECIS` and `NONANTIALIASED_QUALITY`
   (`0x4446a0`). To the puzzle board it adds `arial.ttf` (three times)
   and `vgasys.fon`. `impact.TTF`, `lcdd.TTF` and `bnkgothm.TTF` are
   named only in a table of four entries of about 0x202 bytes (0x481fd0
   to 0x4827d6, Impact twice) that no code refers to *(from the code)*;
   no run has added them, and all the text drawn in the menus, the
   puzzle board, the score screens and the credits was Arial, the
   exam's none of it GDI's (*seen*, the calls reported by a local
   change, not kept). Its installer puts none of them in
   Windows' folder ([game-files.md](game-files.md)): Arial came with
   Windows.
4. It looks, from C: to Z:, for a CD-ROM drive (`GetDriveTypeA` 5)
   whose volume label is `WHEEL3` (`0x40d050`), and takes its `DATA\`
   and `VIDEO\` folders from there. Without one it asks for the CD ("You
   must have the Wheel of Fortune 2003 CD-ROM in your drive") and, if
   cancelled, ends.
5. A multimedia timer's callback (`0x437740`) counts ticks and pulses an
   event; the main thread waits on it for its frames' timing
   (`0x4376f0`).
6. It shows the copyright screen, plays `Video\Infogrames.avi` and
   `Video\artech.avi` (6.0 and 7.1 seconds), then draws the main menu:
   Normal Game, Solo Game, Tournament, Career Statistics, Contestant
   Exam, with Options, Help and Exit. A click or a key during either
   movie stops it and goes straight to the menu, the other movie
   unplayed; on the copyright screen one only takes the screen away
   (0x40dbf0, 0x40dd70) *(from the code)*. A click 4 seconds in, in
   Infogrames', had the menu's set up by 5.4 seconds rather than 17;
   Escape 11 seconds in, in Artech's, by 12.4.

Its end: the game's loop (0x40e170) runs until a screen's handler
returns 0, as the closing's does when its credits are over; it then
stops the sound and the timers (0x40e110) and posts the window its own
message 0x1500 with an exit code, 0. The window keeps the code, writes
step 1's folders back to `wheel.ini` (0x454c40, 0x44fd90), posts itself
`WM_CLOSE` (0x44f316), is destroyed, and on `WM_DESTROY` calls
`PostQuitMessage` with it (0x44f10d); the message loop ends, `WinMain`
returns, and the C runtime calls `ExitProcess(0)` (0x42ba0d) *(from the
code)*. Run, it ends so: a run given 215 seconds stopped at 207.7
([play.md](play.md#exit)).

### The mouse and the keyboard

The input thread waits on the event DirectInput's mouse sets when it
changes (`SetEventNotification`), then reads the mouse's state
(`GetDeviceState`, `0x44f7a0`): relative axes (`DIPROP_AXISMODE` 1,
`0x44f612`). It keeps its own pointer from the movements, held between
0 and the screen's size (`0x44f892` to `0x44f8ec`), on an 800 by 600
screen, and makes Windows' button messages from the buttons' state
before and after (`0x201`, `0x202` for the left). So the pointer is
where the movements have taken it, not where Windows' is, and a press
let go before the thread reads the state isn't seen.

### Its sounds

Its music and effects are WAVs in `menus.dat` and `wheel.dat`, played
through DirectSound. Vanna's lines, `Vanna.dat`'s GSM 6.10 WAVs, go
through the audio compression manager (`acmStreamOpen`, `0x44761d`) to
16-bit PCM: by the first puzzle's board a run opens three streams and
converts 1,651 blocks of 320 samples.

## In Reluva

- **The engine:** `src/engines/artech/artech.cpp` shows the frames of
  `artech::Player` (`host/player.cpp`), which runs the program on a
  thread of its own. The window holds the mouse, its pointer hidden, and
  its movement goes to the game as the mouse's, whole pixels at a time;
  the game draws its own pointer from it. Buttons and keys go as they
  are. DirectSound's output plays on the mixer. Frames aren't paced:
  the game keeps its own time. Leaving while it runs asks first.
- **Game Controls** (`host/controls.cpp`): the launcher lists the
  pointer's four directions (a stick or the pad's arrows by default),
  Click (the left button), Skip or Pause (Escape, which skips the intro
  movies, opens the PAUSED screen and ends the credits), Enter (a typed
  name or solve done) and Roll Credits Faster (Up), and each works from
  whatever it's bound to. The game keeps its own pointer from the
  mouse's movement, so a stick moves it as the mouse would, 600 pixels a
  second at full tilt. The keys the game reads in Windows' table at
  0x46b0d8 are more: letters, digits, Space and Backspace are typing (a
  name, a solve, a letter called), and go to the game as they are,
  unless an action is bound to one; so do the right and middle buttons,
  which its input thread passes on (0x44f985) *(from the code)*, though no screen is known to
  act on. Seen with `reluva` on a virtual display: Escape
  during the intro movies went to the main menu within 3 seconds; with
  Skip or Pause bound to Q, Escape did nothing and Q did the same.
- **Losing focus:** when the launcher pauses, as the window loses focus,
  the engine holds the program too (`Player::suspend`, by the launcher's
  pause handshake). Its threads stop at their next change-over, and the
  clock its `timeGetTime` and multimedia timer go by stops with them, so
  the movies, the turn's clock and the timed games' timer don't move on
  while it's away. Any key or button still held is let go first, as its
  release during the pause would never reach the game. Seen with
  `reluva` on a virtual display (Xvfb): left alone, the two intro movies
  took 12 seconds to the main menu; with the focus taken away for 20
  seconds during the first, they took 12 seconds all the same, 4 before
  and 8 after, the first going on from where it was held. The window was
  black while away, not the held frame dimmed (*seen, not traced*).
  Pause/Break isn't offered yet: the sound, and quitting while paused,
  haven't been tried with it.
- **The process:** `src/engines/artech/host/game_process.cpp`
  (`GameProcess`): 256 MB of memory, the program loaded at its own
  address, the game's folder as drive C: (writes kept in a save folder)
  and as drive D:, a CD-ROM labelled `WHEEL3`, so the check passes with
  the import. Its threads are host threads; DirectX, DirectInput and
  DirectSound are the shared stand-ins.
- **`reluva-tool artech run <game folder> <save folder> [-seconds N]
  [-frames <folder>] [-every <seconds>] [-from <seconds>] [-calls N] [-sound <file.wav>] [-click <seconds> <x>
  <y>]... [-key <seconds> <key>]... [-hold <seconds> <key> <for seconds>]...
  [-type <seconds> <text>]... [-fixed-clock <instructions a millisecond>]`** runs it with no window: for N
  seconds (30 if not given), saving a frame a second (or one each
  `-every` seconds, none before `-from`) as PNGs named by the second (to the
  tenth when kept more often than each second), then says how many instructions ran, how many frames were
  shown, the last N calls to stand-ins (repeats of one of the last four
  counted, not listed), and why it stopped: the first function nothing
  stands in for, by name. `-sound` writes what DirectSound played, at
  22,050 Hz in stereo. `-click` clicks the left button at a point of the
  800 by 600 screen so many seconds in: the mouse moves far up and left
  first, so the game's pointer is in the corner, then to the point,
  with the button held 0.15 seconds. `-key` presses a key (`escape`,
  `enter`, `space`, `left`, `right`, `up`, `down`, a letter or a digit)
  for as long; `-hold` presses one and keeps it down for the seconds
  given (no repeats sent while it's held); `-type` types a text from then on, a key every 0.35
  seconds, a space for " ".
  `-fixed-clock` times the game by the instructions it runs, not the
  host's clock: its milliseconds are the instructions over the number
  given, and each wait with all its threads idle a millisecond more;
  the date it reads is fixed at 1 October 2002, noon UTC, its time
  zone UTC. Its random numbers are seeded by the time, and its threads
  change over by instructions run, so a run with the same input
  repeats exactly, frame for frame, on one computer (checked: two
  40-second runs gave the same 28 frames). At 80,000 a millisecond the
  main menu shows at about 20 seconds and the first board at about 110,
  the game going at about its own speed on a fast computer.
- **What the shared stand-ins gained for it:** INI files
  (`win32_profile.cpp`), GDI's regions (`win32_region.cpp`), `mmio`
  (`win32_mmio.cpp`), Video for Windows' codecs on Reluva's Indeo 5
  decoder (`win32_vfw.cpp`), the audio compression manager's GSM 6.10
  streams on Reluva's decoder (`win32_acm.cpp`,
  [gsm610.md](../../../../../common/audio/gsm610.md)), TrueType fonts
  a program adds (`win32_fonts.cpp`), rectangles, `PulseEvent` as
  Windows has it between three threads or more, DirectInput's event
  notification, DirectX 6's interfaces, and a clipper's clip list
  ([windows.md](../../../../../common/x86/windows.md),
  [directx.md](../../../../../common/x86/directx.md)).
- **Its fonts:** Arial is this computer's, as Windows' was the game's:
  Windows' own, the same file from macOS or Linux's core fonts, else
  Liberation Sans, made to its measurements. The players' names and the
  scores are drawn in it. The game names Impact, LCDD and Bank
  Gothic but never adds them, so they aren't looked for. `vgasys.fon`,
  a bitmap font, isn't read.

## Sources and checks

- **Where the facts come from:** runs of `reluva-tool artech run` on an
  import of the English CD, the calls each made, and `Wheel3.exe`'s code
  at the addresses given, read with `reluva-tool pe-disasm`; Microsoft's
  documentation of the Windows and DirectX functions.
- **How it was checked:** the engine run on the import, its mouse and
  keys given at times and its screens kept every 5 seconds (a harness
  of the moment, not kept): the menus, the set-up, the opening, then
  the first puzzle, a spin to $600, T called and shown twice, the score
  $600. Before it, the frames a 60-second run saved, looked at:
  the copyright screen at 1 second, the intros' frames, and the main
  menu from 14 seconds, as the movies' 13 seconds put it. A 130-second
  run given clicks and keys, its frames looked at: the players' count,
  the game's length, "tom" typed into Player 1's name in Arial, Hawaii,
  the opening movie, Vanna, and the board with "SHOW BIZ". Its sound
  written with `-sound`: the music, and sound all through the opening.
  Her voice in it, by ear, isn't checked yet. When the menu shows varies
  with the computer's load: from 14 to 30 seconds in. The shared
  stand-ins have tests: `common.unit.windows_media`,
  `common.unit.gsm610`, `common.unit.windows` and `common.unit.indeo`.

## Open questions

- Whether any of the game's movies are played with 1 at the first
  block's 0x28, the colours stretched: the callers' value isn't traced.

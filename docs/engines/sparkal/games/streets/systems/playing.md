# Streets of SimCity: playing it in Reluva's window

> **Status:** partial · **Code:** `src/engines/sparkal/host/player.h`, `src/engines/sparkal/file_chooser.h`, `src/engines/sparkal/sparkal.cpp` · **Checked against:** the English CD's `Streets.exe` run in Reluva's x86 emulator, its menus taken through by scripted input, and its code where marked · **Confidence:** seen, not traced unless marked

## Overview

Phase 5 of the plan ([PLAN.md](../PLAN.md#phases)): the game's own
program, run as [hosting.md](hosting.md) describes, played from the
launcher. It runs on a thread of its own; its frames are shown in
Reluva's window; the keyboard, mouse and game controllers are passed to
it, and its DirectSound is heard through Reluva's mixer. Its menus, the
careers, the garage, the car lot and Player's Choice, which drives a
city of SimCity 2000's, all work, and it drives into its software 3D,
with its radio ([radio.md](radio.md)). What a drive holds is in
[driving.md](driving.md).

## How it works

### The way through the menus

As seen in runs, with the clicks and keys given:

1. The intro movie plays in the television; **Esc** ends it and goes to
   the main menu. A click doesn't.
2. The main menu: New Game, Load Game, Player's Choice, Network and Car
   Factory, in green, the one chosen paler; Exit beside, under the
   television's buttons. **Enter** takes the one chosen, a click any.
3. **New Game** asks for the player's name in a box of its own
   ("Enter Player Name"), typed, with OK and Cancel. Then a list of the
   careers (Apocalypse, Continuous Fire, Death at the Mall, Drug House
   Raid, Forever War, In the Name of Glory) beside five slots, numbered.
4. A career starts with a movie, a car's headlights in the night, then
   the **garage**: the car, its tires, engine, frame and armour, what
   mending them costs, a schematic of it, Full Service and Exit; the
   licence plate and money ($5,000) at the top. Its Car Lot plate does
   nothing here.
5. **Exit** leaves the garage for the city: the career's first task on
   the screen ("Earn $3500 in deliveries."), its name over the street,
   a clock, the dashboard and the map. The arrows drive.
6. **Player's Choice** opens Windows' Open dialog in `cities\` for a
   `.sc2` city ([below](#the-open-dialog)), then asks how hard: Sunday
   Driver, Bad Hair Day, Commuter's Revenge or Crush Hour. Its garage
   has $100,000, and its **Car Lot** plate opens the car lot: the cars
   built in the Car Factory, three to a page, each with its price and
   parts, with Buy, Sell, Delete and Done. The help says as much: cars
   are bought only in a Death Match's or a Player's Choice garage.
7. **Car Factory** opens the factory: the car's value, the parts by
   kind, a schematic, Save, New, Load and Delete, and Exit. A kind
   chosen opens its parts, each with its price and a line about it,
   with Buy, Sell and Done. Save, with no engine bought, says "This car
   needs an engine before we can deliver it."; with one, it writes the
   car to `games\New Cars\<its plate>.car`, asking no name, and says
   it has been delivered, to be bought in a garage's car lot *(seen,
   not traced)*.

### Input

The program's window procedure (0x5541b0) takes the object the window
belongs to from the window's own extra bytes (`GetWindowLongA` with
index 0; its class asks for 4, at 0x4a6204) *(from the code)*, and
calls it with each message; with none it passes the message to
`DefWindowProcA`. Its keys and mouse buttons are window messages; a
press of a button captures the mouse (`SetCapture`) and its release
asks who has it (`GetCapture`). `WM_CLOSE`, like `WM_DESTROY`, clears
a flag of the game's and goes no further (0x55428e) *(from the code)*;
the game then asks "Are you sure you want to quit?", with Yes and No,
and Yes writes `streets.cfg` and ends the program with 0 *(seen, not
traced)*.

### The game's boxes

The name box, the careers' and Player's Choice's boxes are drawn on
off-screen surfaces with no palette of their own, their text written
with GDI (`DrawTextA` on the surface's device context) in colours given
as `PALETTERGB`. On Windows a surface's device context has the
display's palette, so the text comes out in the colours asked: green
for the menu, orange for OK and Cancel.

### The game's text

All the menus' and the garage's words are Windows' TrueType text:

- **Its fonts.** The game adds its own `fonts\Hatten.ttf`
  (`AddFontResourceA`, 0x538de6), whose family is Haettenschweiler, and
  makes its fonts with `CreateFontA` (0x538d4a) by a cell's height:
  Haettenschweiler at 36 (the main menu's items) and 12, Arial from 12
  to 20, some bold *(from the code)*. All ask for the
  default quality, character set and pitch.
- **The two with no name.** Two fonts, of 18, are made with a face that
  is a few bytes of no name, regular and bold ("Enter Player Name",
  "Please Stand By"). Windows' font mapper gives another face for
  them; the recordings show Arial *(seen, not traced)*.
- **How it's drawn.** The text is all `DrawTextA`: with
  `DT_WORDBREAK` to draw, and `DT_CALCRECT` with `DT_NOPREFIX` to
  measure. `GetTextMetricsA` is asked only for a debug window's font
  (0x5068ff); `EnumFontFamiliesA` (0x511d8f) only on a path for Swiss
  German (locale 0x807, a font `Bariel.ttf`) that runs don't reach
  *(from the code)*.
- **Its sizes** are Windows': a height is a cell's, and the em is the
  largest whose cell fits in it. In part 1 of the recordings, at the
  careers (15 s) and the garage (30 s), Arial of 14, 16 and 18 (bold)
  is drawn at 11, 13 and 15 pixels to the em: capitals 7 to 8, 9.3 and
  10 pixels tall, "Death at the MALL" 88 pixels wide, "FULL SERVICE" 91.
  Arial's Windows ascent and descent scaled would make them 12, 14 and
  16, and at 14 to the em "FULL SERVICE" is 97 pixels wide, more than
  its plate's 95, so it would break onto a second line, cut off
  *(seen, not traced)*.
- **Black and white:** each pixel set or not, not smoothed, as the
  recordings show it on the game's screen of 256 colours *(seen, not
  traced)*.

In Reluva the emulator draws it so, in `Hatten.ttf` and in this
computer's Arial, or Liberation Sans, which has Arial's widths, where
there's no Arial
([truetype.md](../../../../../common/truetype.md#for-windows-gdi)).
Without either, the text is in Reluva's built-in font.

### The mouse pointer

The pointer is the game's own arrow, drawn by Windows over its screen:

- **Its picture** is the program's cursor 104 (a cursor group of one, a
  32 by 32 cursor of black and white): a white arrow edged in black,
  its hotspot at its tip, (11, 7), as the resource has them *(confirmed)*.
- **Set once,** as the window's class is registered (0x4a6222, at
  0x554070): `LoadCursorA(instance, 104)`, then `SetCursor` with it.
  The class has no cursor of its own, and the window procedure doesn't
  answer `WM_SETCURSOR`, so Windows puts no other over it. With a flag
  set (0x6906c4, by 0x53a730) it's `SetCursor(NULL)` instead, which
  hides it; at that point the flag isn't set *(from the code)*.
- **Always shown:** the program never calls `ShowCursor`, and takes the
  mouse as Windows' messages, not through DirectInput, which would hide
  it *(from the code)*. The recordings show it over the menus, the
  garage, a drive (on the dashboard's radio, where the player left it)
  and Esc's panel *(confirmed)*.

In Reluva the window shows that picture in place of this computer's
pointer, scaled as the frame is; Reluva's own file box and help viewer,
which stand for Windows' dialogs, show this computer's.

### The open dialog

The program calls `GetOpenFileNameA` (0x5137a0) with flags
`OFN_LONGNAMES` only, no hook or template, the name `C:\cities\*.sc2`
and as filter a copy of only its first string, "SimCity Files
(*.sc2)": the copy (0x4a8dba) stops at the first nul, so the pattern
after it is whatever was on the stack *(from the code)*. Windows lists
what a name with wildcards matches, so the dialog shows the cities.
The answer is written back as the full path. The program's
`GetSaveFileNameA` (0x5138c3, reached from 0x410477 through 0x482e40)
saves a course, "Streets of SimCity Course Files (*.ssc)"
*(from the code)*; which screen offers it isn't checked. Load Game's
dialog is in [driving.md](driving.md#careers-saved-and-loaded).

### Temporary files

The program's C runtime makes temporary files in its folder, named
`t80.`, `t80.1`, `t80.2` and so on in base 32, a dozen or more for a
career started; its `_open` asks for them to be deleted when closed
(`_O_TEMPORARY`, as `FILE_FLAG_DELETE_ON_CLOSE`, 0x5b3ff2)
*(from the code)*.

### Sound

DirectSound plays the menus' music from the first seconds and through
the drive, in runs recorded at 22,050 Hz. The car's radio plays
through it too, a few seconds into a drive: its stations, when it
plays and its settings are in [radio.md](radio.md).

## In Reluva

- **`sparkal::Player`** (`src/engines/sparkal/host/player.h`, `.cpp`):
  the program on a thread of its own, its frames kept for the engine's
  thread, no more than 60 a second, as a display's vertical blank
  allowed. The input waiting is passed on at each frame and whenever
  the program looks for a message and finds none: the mouse at its
  place in the frame, its buttons, keys as Windows' virtual keys and
  scan codes, and up to two controllers as joysticks. `askToClose`
  posts `WM_CLOSE` to the game's window and leaves the game to ask
  whether to quit. The player going posts it too, and stops the program
  after 3 seconds if it hasn't ended. A file dialog waits for the
  engine's answer; the player going cancels it. `suspend` holds the
  program for the launcher's pause, through the process's pause gate
  (`Win32Process::suspensionHandle`): the keys and buttons held are let
  go of first, so none is down when it goes on, and the program's clock
  stops meanwhile. It refuses in a network session
  (`DirectPlay::inSession`), as the others would wait on this copy, or
  if the program doesn't stop within half a second (a file dialog or
  the help open).
- **`SparkalEngine`** (`src/engines/sparkal/sparkal.cpp`): the window 640
  by 480, the frames shown as they come, the game's pointer shown in
  place of the system's ([The mouse pointer](#the-mouse-pointer)), the
  mixer playing what DirectSound plays, and the launcher's Game
  controller setting (`joystick`), and the launcher's pause, for focus
  lost or Pause/Break, through `Player::suspend`. Closing the window closes the
  game's, which asks whether to quit and saves its settings if so, as
  on Windows. Reluva asks instead ("Quit anyway?", as what isn't saved
  would be lost) when the window is closed with a file dialog open, or
  again within 10 seconds of the game's being asked, or Ctrl+F5 is
  pressed.
- **`sparkal::FileChooser`** (`src/engines/sparkal/file_chooser.h`,
  `.cpp`): Reluva's own box for the game's Open and Save dialogs, over
  its last frame in the green of its menus: the files the dialog lists,
  ten rows at a time, chosen with the arrows, Page Up and Down, Home,
  End, a letter, or the mouse and its wheel; Enter or a second click
  opens, Esc cancels. Saving, a name can be typed.
- **The shared emulator** ([windows.md](../../../../../common/x86/windows.md),
  [directx.md](../../../../../common/x86/directx.md)) gained a window's
  extra bytes, `FILE_FLAG_DELETE_ON_CLOSE`, comdlg32's Open and Save
  dialogs put to the host (`Win32Process::fileDialog`), and an 8-bit
  surface's device context in the primary's palette.
- **`reluva-tool sparkal host`** takes the game through its menus:
  `-input "<seconds>:<what>,..."`, a key (held for `:<seconds>`), or the
  mouse moved to or clicked at a place on the frame (`move:<x>:<y>`,
  `click:<x>:<y>`), or the window closed (`close`), the seconds
  counted from the frame `-after` names,
  each said with the frame it came at;
  `-choose name` answers the next file dialog; `-wav file` records what
  DirectSound plays.

## Sources and checks

- **Where the facts come from:** runs of `reluva-tool sparkal host` on
  the English CD imported, with scripted input, their frames written
  out and looked at, and `-files` and `-calls` for what the program
  opened and called; the program's code at the addresses given; the
  game's help file for the car lot.
- **How it was checked:** each screen above reached and looked at; a
  drive of 20 seconds with the arrows; the sound recorded through the
  menus and a drive, never silent after the first seconds; a car built
  in the Car Factory, saved and read back by `reluva-tool sparkal
  miff`; the window closed in a drive, the question answered Yes and
  `streets.cfg` written. `sparkal.unit.host` checks the player without a program,
  `sparkal.unit.chooser` the chooser, `sparkal.engine` the engine
  started on a stand-in program, and `common.unit.windows` and
  `common.unit.drives` what the emulator gained.

## Open questions

- Which screen saves a course (`GetSaveFileNameA`).
- What the temporary files hold.
- Whether the garage's Car Lot plate, where it does nothing, shows it's
  closed on Windows.

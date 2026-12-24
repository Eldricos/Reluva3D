# Streets of SimCity: driving a city

> **Status:** done · **Code:** none of its own; the game's program, run as [hosting.md](hosting.md) describes, with what the shared emulator gained for it · **Checked against:** the English CD's `Streets.exe` run in Reluva's x86 emulator with scripted input, its frames looked at, its help file, its code where marked, and recordings of the original · **Confidence:** seen, not traced unless marked

## Overview

Phase 6 of the plan ([PLAN.md](../PLAN.md#phases)): a city driven in
the game's software renderer, its missions, the drivers the computer
plays, its settings and saves. As with the menus
([playing.md](playing.md)), the game's own code does all of it; what
Reluva needed were more of Windows' drawing calls, for the settings
panel, the help key's call, and the careers' folder the installer
makes, without which no career was saved. Driving, pickups, the views, the
targeted drivers, the settings panel, leaving a city and the careers
saved all work, at 30 to 60 frames a second, the game's clock keeping
real time.

## How it works

### A drive

A drive starts when the garage's Exit is clicked: the city from the
driver's seat, the dashboard, the map and a clock; a career's mission
and its timer. The car drives with the arrows. Driving into something
in the street picks it up, as the help says *(published)*. It opens
with the city's name in red letters across the view ("APOCALYPSE"),
then a white-out that fades back to the street, in the original as in
Reluva *(confirmed)*.

### Day and night

The game draws its cities by day or by night as the computer's clock
says: 0x44c570 takes the hour from the local time (`localtime`, by
0x54ce10 and 0x54cf80) and calls it day from 6 to 18, and the start of
a drive (0x4ddb8a) sets a flag of night (0x5e7820) when it isn't
*(from the code)*. By night the sky is dark and the windows lit; by
day the sky is pale and the windows dark. Recordings of the original
made by day show the day; Reluva gives the program the machine's own
local time, so a drive at midnight is drawn by night, and with the
clock at noon by day, as the recordings *(confirmed)*.

### The rear-view mirror

M toggles the rear-view mirror ("Toggle Rearview Mirror" among the
Controls page's commands), in the driver's seat: the street behind,
drawn in a picture of its own every other frame, under `mirror.bmp`,
at the top right (0x456630, called from 0x453df6 when the view's
field 4 is set) *(from the code)*. Nothing in the program sets that
field before M does: the view's constructor (0x451060) leaves it as
the memory was, and it isn't in `streets.cfg` or the career's file
*(from the code)*. On Windows the mirror is on from the first drive,
in a fresh install with a new game as in the recordings of the
original *(confirmed)*: Windows' heap leaves that memory not zero,
where the emulator's starts as zeros, so Reluva sets the field once
the view is made ([In Reluva](#in-reluva)).

### The help

F1, in the menus as in a drive, asks Windows' help viewer for the help
file's contents (`WinHelpA` with `HELP_INDEX`, 0x43c953, from a method
of the class whose table is at 0x5c3ec8) *(from the code)*:
`C:\help\English\streets.hlp`, as a run asks it *(confirmed)*. The
manual's and the key card's Keyboard Command Chart give Help first, in
the font they print keys in, where F3 and F4 are the 3 and 4 the help
calls them *(published)*. Windows' viewer opens beside the game; the
CD's readme says that in full screen it switches to the desktop and
can leave the game out of reach, and that F1 or `?` in the game's Open
dialogs does the same *(published)*. Whether the game goes on behind
the viewer when it's in a window isn't known
([Open questions](#open-questions)).

### Keys

From the game's help *(published)*, those marked tried in Reluva's runs:

| Key | What it does |
|---|---|
| Arrows | Drive (tried) |
| Esc | The settings panel, the game paused (tried) |
| F1 | The help, through Windows' help viewer, at its contents (tried: see [The help](#the-help)) |
| F3 | The scenario's progress (tried) |
| F4 | The dashboard off and on: the Front view (tried) |
| C | The Chase views, one after another (tried) |
| M | The rear-view mirror on and off: from the Controls page, not the help (tried) |
| T, Shift-T | Target another driver, or the nearest: "Target Selected: Rogue" on the screen (tried) |
| F10 | Destroy the car, to come back mended somewhere in the city (tried) |
| - and = | Zoom the city map out and in (tried) |

### Speed

The game times itself by the clock, not by its frames: in a career's
drive, 40 seconds of this machine's time moved the mission's clock
from 00:03 to 00:43, and its countdown from 19:56 to 19:16. Reluva
gives it the time as it passes (`timeGetTime`, `QueryPerformanceCounter`),
so it plays at its own speed however many frames it draws: about 60
a second in `Arena.sc2`, 30 to 45 in a career's city, the player's
window showing no more than 60.

### The drivers the computer plays

The help names the kinds: civilians, cops, hunters, who are after the
player and may be disguised as either, and rogues, which an episode's
player has to destroy *(published)*. T targets them one after another,
and the map flashes the one targeted. In the runs they drove the city
with the player. In the Apocalypse career T selected a rogue, and
Shift-T kept it, as the nearest; in Player's Choice's Arena T selected
a hunter in one run and showed nothing in another, perhaps with no
driver near.

### The settings panel

Esc opens a panel over the drive, with Graphics, Sound, Controls,
Leave City and Continue. Each of the first three opens its own page:
Controls lists the keys and lets them be changed
([formats/input-cfg.md](../formats/input-cfg.md)), drawn with GDI's
lines and rectangles. Leave City asks "Are you sure you want to leave
this city?" in a box with Yes and No, its text wrapped by `DrawTextA`;
Yes goes back to the main menu.

### Settings kept

The program reads `streets.cfg` and `input.cfg` from its folder as it
starts. Its Exit button in the main menu writes `streets.cfg` (280
bytes) and ends the program with 0; the next start reads it back.
Closing the window asks "Are you sure you want to quit?" first, and
Yes saves them too ([playing.md](playing.md#input)).
`input.cfg`, the keys, isn't written while they're left as they are:
the Controls page's OK writes it once one has changed
([formats/input-cfg.md](../formats/input-cfg.md)).

### Careers saved and loaded

A career is a file of its own, `games\careers\<the player's
name>.str`. New Game looks for it when the name is given (0x572b30,
which puts `.str` after the name and opens it with `rb`, 0x572daf) and
writes it at once (0x5727c0, called at 0x572e89): opened with `wb`
under the full name the game's paths give it (0x533220), then, if that
fails, with `games\careers\` put before that full name again, which
can't be opened either *(from the code)*. In a run, Joe's career was
1,252 bytes.

An episode's end saves it again: the function that ends an episode
(0x573380, which logs "Ending Episode") brings the career up to date
and calls the same save *(from the code)*. Leave City in a career's
drive ends the episode so (from 0x44ecf7, seen by the return addresses
on the stack as the file was written): Joe's career was written again,
1,462 bytes, and the game went back to the career's screen with the
same episode lit. The help says the career is saved when an episode is
finished *(published)*; one won wasn't reached in a run, but it's the
same function's other caller (0x42a1a5) *(inferred)*.

The installer's script makes `games\careers\`, empty
(`setup\SETUP.INS`), and the program never makes it: Windows won't
make a file in a folder that isn't there, so without it no career is
written. Load Game in the main menu opens Windows' Open dialog, "Open A
Streets of SimCity Career Game", on `games\careers\*.str`, which
Reluva shows in its own box ([playing.md](playing.md#in-reluva)).
Joe's career chosen there, the game reads it and goes to the career's
screen, the six careers beside the five episodes, the first lit, as
New Game does.

## In Reluva

- **`sparkal::GameProcess`** (`src/engines/sparkal/host/game_process.h`,
  `.cpp`) makes `games\careers\` in the save folder before the program
  starts, as the installer would: an import holds only files, and the
  CD has none in that folder.
- It turns the rear-view mirror on once the drive's view is made
  (0x6ef44c, of the class whose table is at 0x5c3e1c), by setting its
  field 4 as Windows' memory left it; M then turns it off and on as in
  the original. Only once, so that a player's M isn't undone, and only
  in a view of this release's class.

The shared emulator ([windows.md](../../../../../common/x86/windows.md))
gained, for the drive and its panel:

- pens and lines (`CreatePen`, `MoveToEx`, `LineTo`) and `FillRect`,
  for the Controls page, which ended the run without them;
- `DrawTextA`'s word breaks (`DT_WORDBREAK`), for Leave City's box,
  whose text ran out of it without them;
- `GetTextMetricsA`, `EnumFontFamiliesA`, `UnrealizeObject` and
  `GetSysColor`'s colours;
- a window's scroll bars, kept but not drawn;
- `WinHelpA`, which passes the help asked for to the host
  ([The help](#the-help)).

The help is shown by the engine (`src/engines/sparkal/sparkal.cpp`), in
Reluva's help viewer, the one Yahtzee's and Midtown Madness 2's menus
use ([winhelp.md](../../../../../common/winhelp.md)): its Contents, the
topics in the file's order as there's no `.CNT` beside it, its Index
and Find, over the game at 640 by 480. The game's thread waits in
`WinHelpA` until it's closed (`sparkal::Player::showHelp`), so a drive
stands still meanwhile, its clock too; keys and buttons let go of
reach the game still, so none is left held when it goes on
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).

## Sources and checks

- **Where the facts come from:** runs of `reluva-tool sparkal host`
  with `-input` (Player's Choice with `Arena.sc2`, and the Apocalypse
  career), their frames written out with `-shots` and looked at, and
  `-files` and `-calls` for what the program opened and called; the
  game's help file (`help\ENGLISH\STREETS.HLP`) for the keys and the
  drivers; the program's code at the addresses given; recordings of
  the original, a player's career in eight parts published on
  YouTube, by day.
- **How it was checked:** each key in the table marked tried was
  pressed in a drive and its effect seen; the settings panel's pages
  and Leave City's Yes; the main menu's Exit, `streets.cfg` written and
  read at the next start; a career written by New Game, chosen in Load
  Game's dialog in the next run and read back, and written again by
  Leave City; the mission's clock against this machine's over 40
  seconds; the drives of the recordings' first part against Reluva's
  of the same career, frame by frame; F1 at the main menu and in a
  career's drive, through the whole engine on a scripted window, its
  screens written out: the help's Contents, a topic with its picture,
  Esc back and Esc to close, the game going on, the drive's clock
  having stood still. The program's file
  calls were followed with `-files`, and where each was made from by
  the return addresses on its stack. `sparkal.unit.host` checks the
  careers' folder and a career written in it, and the help's wait;
  `common.unit.windows` what the emulator gained, `WinHelpA` given to
  the host among it; `common.unit.windows_resources` a help file of
  uncompressed blocks read past its first.

## Open questions

- What a career's `.str` holds.
- The career saved when an episode is won: not reached in a run, as
  that takes playing one through. The recordings show the end: "YOU
  WON!" in the game's box, then a movie in a box on black, a car
  arriving at a city hall to a crowd *(confirmed)*.
- What frame rates the original had on the hardware it was made for.
- Whether the game goes on behind Windows' help viewer when it's run in
  a window, or stands still as Reluva's does.

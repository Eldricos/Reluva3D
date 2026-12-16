# Streets of SimCity: driving a city

> **Status:** partial · **Code:** none of its own; the game's program, run as [hosting.md](hosting.md) describes, with what the shared emulator gained for it · **Checked against:** the English CD's `Streets.exe` run in Reluva's x86 emulator with scripted input, its frames looked at, its help file, and its code where marked · **Confidence:** seen, not traced unless marked

## Overview

Phase 6 of the plan ([PLAN.md](../PLAN.md#phases)): a city driven in
the game's software renderer, its missions, the drivers the computer
plays, its settings and saves. As with the menus
([playing.md](playing.md)), the game's own code does all of it; what
Reluva needed were more of Windows' drawing calls, for the settings
panel, and the help key's call. Driving, pickups, the views, the
targeted drivers, the settings panel and leaving a city all work, at
about 58 frames a second in Player's Choice's `Arena.sc2` and about 30
in a career's city.

## How it works

### A drive

A drive starts when the garage's Exit is clicked: the city from the
driver's seat, the dashboard, the map and a clock; a career's mission
and its timer. The car drives with the arrows. Driving into something
in the street picks it up, as the help says *(published)*.

### Keys

From the game's help *(published)*, those marked tried in Reluva's runs:

| Key | What it does |
|---|---|
| Arrows | Drive (tried) |
| Esc | The settings panel, the game paused (tried) |
| F1 | The help, through Windows' help viewer (tried: see [In Reluva](#in-reluva)) |
| F3 | The scenario's progress (tried) |
| F4 | The dashboard off and on: the Front view (tried) |
| C | The Chase views, one after another (tried) |
| T, Shift-T | Target another driver, or the nearest: "Target Selected: Hunter" on the screen (tried) |
| F10 | Destroy the car, to come back mended somewhere in the city |
| - and = | Zoom the city map out and in |

### The drivers the computer plays

The help names the kinds: civilians, cops, hunters, who are after the
player and may be disguised as either, and rogues, which an episode's
player has to destroy *(published)*. T targets them one after another,
and the map flashes the one targeted. In the runs they drove the city
with the player, and T found a hunter in the Arena.

### The settings panel

Esc opens a panel over the drive, with Graphics, Sound, Controls,
Leave City and Continue. Each of the first three opens its own page:
Controls lists the keys and lets them be changed, drawn with GDI's
lines and rectangles. Leave City asks "Are you sure you want to leave
this city?" in a box with Yes and No, its text wrapped by `DrawTextA`;
Yes goes back to the main menu.

### Settings kept

The program reads `streets.cfg` and `input.cfg` from its folder as it
starts. Its Exit button in the main menu writes `streets.cfg` (280
bytes) and ends the program with 0; the next start reads it back.
Reluva's player posts `WM_CLOSE` when its window is closed, so the
settings are saved then too ([playing.md](playing.md#in-reluva)).
`input.cfg`, the keys, isn't written while they're left as they are.

### Careers saved and loaded

The game's help says a career is saved by itself when an episode is
finished *(published)*. Three of the program's functions build names
in `games\careers\` (0x5723d0, 0x5727c0 and 0x572b30, which also puts
`.str` after one) *(from the code)*; which of them saves isn't traced.
The installer's script makes the folder (`setup\SETUP.INS`). Load Game in the main
menu opens Windows' Open dialog, "Open A Streets of SimCity Career
Game", on `games\careers\*.str`, which Reluva shows in its own box
([playing.md](playing.md#in-reluva)). The emulator makes a file's
folders when it's first written in the save folder, so a career's file
has somewhere to go.

## In Reluva

The shared emulator ([windows.md](../../../../../common/x86/windows.md))
gained, for the drive and its panel:

- pens and lines (`CreatePen`, `MoveToEx`, `LineTo`) and `FillRect`,
  for the Controls page, which ended the run without them;
- `DrawTextA`'s word breaks (`DT_WORDBREAK`), for Leave City's box,
  whose text ran out of it without them;
- `GetTextMetricsA`, `EnumFontFamiliesA`, `UnrealizeObject` and
  `GetSysColor`'s colours;
- a window's scroll bars, kept but not drawn;
- `WinHelpA`, which shows nothing: F1 goes on with the drive rather
  than ending the run ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** runs of `reluva-tool sparkal host`
  with `-input` (Player's Choice with `Arena.sc2`, and the Apocalypse
  career), their frames written out with `-shots` and looked at, and
  `-files` and `-calls` for what the program opened and called; the
  game's help file (`help\ENGLISH\STREETS.HLP`) for the keys and the
  drivers; the program's code at the addresses given.
- **How it was checked:** each key in the table marked tried was
  pressed in a drive and its effect seen; the settings panel's pages
  and Leave City's Yes; the main menu's Exit, `streets.cfg` written and
  read at the next start; Load Game's dialog. `common.unit.windows`
  checks what the emulator gained.

## Open questions

- Whether a career's `.str` is written when an episode ends, and read
  back by Load Game: an episode wasn't finished in a run, as that
  takes playing it.
- Whether the frame rates match the original's on the hardware it was
  made for; the game's clocks are the emulator's, in real time.
- The help's F10, - and =, not tried.

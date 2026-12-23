# The Crystal Key: commands

> **Status:** done · **Code:** `src/engines/ishell/game/commands.cpp`, `src/engines/ishell/game/scripts.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

## Overview

An event runs a list of commands. The Crystal Key uses about 50 of them.
Most name a `Target`, the element itself unless given.

## How it works

"Default" is what is done when a property isn't set.

### Conditions and loops

- `cIfCookieCommand` runs its commands if a cookie compares with a value:
  as whole numbers if both are, else as text. `Mode` is `ExecuteEqual`
  (default), `ExecuteDifferent`, `ExecuteLess`, `ExecuteLessOrEqual`,
  `ExecuteMore` or `ExecuteMoreOrEqual`. `ValueFlag` makes the value
  another cookie's name. Whether text is compared by case isn't settled;
  Reluva does *(inferred)*.
- `cElseIfCookieCommand` and `cElseCookieCommand` run only right after
  one that failed.
- `cRepeatCommand` either repeats while such a comparison holds
  (`repeatWhile`, default), or counts (`repeatWith`) from `initValue` to
  `EndValue` by `StepValue` in the cookie `StartValue`. The cookie is read
  again after each turn, so its commands can end the loop.

### Cookies

| Command | What it does |
|---|---|
| `cDoCookieCommand` | sets a cookie, or adds (numbers, else joined text), subtracts (`ExecuteSubstract`, its own spelling), multiplies, divides |
| `cFieldCookieCommand` | a field's text to a cookie, or back |
| `cTimeCookieCommand` | a clock's time to a cookie in its `TimeScale`, or back |
| `cMouseCookieCommand` | the pointer's x or y, on the screen |
| `cPositionCookieCommand` | an element's x or y, to or from a cookie |
| `cPropertyCookieCommand` | a property of an element, such as `Shown` |

### Elements

| Command | What it does |
|---|---|
| `cTokenCommand` | sends a message: to all (default), to an element, or to it and what's in it or around it |
| `cShowCommand`, `cEnableCommand` | shows or enables; `Mode` is `Set`, `Clear` or `Toggle` |
| `cRunCommand` | starts or stops a clock, from the start with `Rewind` |
| `cSetTimeCommand`, `cSetRateCommand` | moves a clock (to the start by default; times are in thousandths unless `TimeScale` is set); its speed |
| `cSetFlipbookCommand` | which cell of a picture is shown |
| `cSetBoxCommand` | how a box is drawn: nothing, or a filter |
| `cSetElementCursorCommand`, `cSetRuntimeCursorsCommand` | pointers |
| `cFieldTextCommand`, `cFocusCommand` | a field's text; who gets the keys |

### Files and documents

| Command | What it does |
|---|---|
| `cBrowseCommand`, `cBackCommand` | another document, or the last, in the nearest `cDocument` around; in the runtime with `All` |
| `cSwitchURLCommand` | another file for an element |
| `cKR_SwitchPlus` | the same, its name maybe a cookie's, with `*` for the old file's; its elements get `cKR_SwitchPlus_Event` before (`Flag` true) and after (false) |
| `cASURLVariableCommand`, `cASURLComputeCommand` | an element's file name to a cookie; a part of a name |
| `cGetAtListCommand` | a file name from a `cListMedia`, by number, to a cookie or an element |
| `cDiskChangeCommand` | asks for a CD |

### Lists, text files and tables

- `cKR_CollectionCommand` keeps a list in one cookie: "kR01", then the
  items joined by the byte 0x1d. `Append` is the default. Numbers start
  at 1; out of range, `GetAt` gives "void" and the others do nothing.
- `cKR_ScriptCommand` runs one of Kromo's scripts. The game uses `Open`,
  `Find`, `ReadUntil`, `ReadLength` and `Close` on text files,
  `BeginsWith`, and `CheckIntersecting`, which tells whether two elements'
  rectangles overlap.
- `cASTableDoRowCommand` picks a row of a [table](../formats/tables.md)
  and copies it to the cookies its columns name, or the cookies to it.
  `cASTableDoTableCommand` writes the file.

### Sound, screen and the rest

- `cSwitchAmbientCommand` and `cRunAmbientCommand` set and run the one
  background sound, whatever document is shown. The cookies `AmbientUrl`
  and `AmbientRunning` tell of it. `cSetAmbientVolumeCommand` has 8 steps:
  0, 37, 74, 110, 147, 183, 220 and 256 of 256.
- `cQuickTimeEffectCommand` dissolves to the next picture, in half a
  second unless `Duration` says otherwise.
- `cPauseCommand` stops everything, for a number of 60ths of a second.
- `cMouseCommand`, `cRefreshCommand` and `cQuitCommand` do as they say.

## In Reluva

`Runtime::handlers` names the function for each command. One with no
function is reported once met. Ones that need nothing done do nothing: the
CDs' names, the codecs' licences and the authors' notes. A CD is always
"in", as both are in one folder. A loop that hasn't ended in 100,000 turns
is stopped and reported.

Two events are never sent, as no CD is ever missing: `cAskForDiskEvent` and
`cWrongDiskEvent`.

## Sources and checks

- **Where the facts come from:** each command's class in the runtime's
  libraries, and the game's `Scripts/`.
- **How it was checked:** `ishell.unit.runtime`, on titles made in code,
  and the whole game played by `reluva-tool ishell play` with none
  reported.

## Open questions

- Whether `Find` leaves a text file at the start of what it found or
  after it. The game's documents work with either.

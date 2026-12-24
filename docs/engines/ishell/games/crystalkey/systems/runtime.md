# The Crystal Key: the runtime

> **Status:** partial · **Code:** `src/engines/ishell/game/runtime.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

## Overview

What iShell does with [documents](../formats/documents.md): it loads one,
shows its elements, and runs the commands of their events as the player
points, clicks and types and as time passes. The [commands](commands.md)
and the [drawing](drawing.md) have their own pages.

## How it works

Names in this page, such as `cShellRuntime.Refresh`, are classes and
methods of `Nutshell.dll` and of the plugins in `Plugins/`
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods)).

### The document shown

One document is shown at a time; elements of type `cDocument` show others
inside it. A title starts with the one `Applic.run` names, `001_Main.k`.
Asked for another (`cShellRuntime.SetURL`), the runtime keeps the old
one's name to go back to, turns the mouse off, and shows the new one once
it's loaded. A `cDocument` has its own names to go back to, and doesn't
load a document it's already inside.

All of a document's elements are there before the first one's file is
loaded (`InitializeK`, then `InitializeC`), so an element can send tokens
to those after it as soon as it's loaded; the save page's table does.

An element whose file is changed is taken out and put back, with all it
holds: it comes on again as if new.

### A display

`cShellRuntime.Refresh` runs after each turn of the loop and after each
click. When a document or an element's file has just been loaded, it:

1. lays the elements out ([drawing.md](drawing.md#layout));
2. runs `cOffscreenEvent` of each element newly loaded, outer ones first;
3. draws, with a transition if a command asked for one;
4. turns the mouse on, and runs `cOnscreenEvent` of the same elements.

Otherwise it only draws, if anything has changed.

### Events

An event is a class, its conditions, and its commands. Of an element's
events, only the first that matches runs. One marked `Commented` matches
but does nothing *(inferred)*. Events that run events stop 32 deep. If an
element is taken out by one of its own commands, the rest aren't run.

| Event | When |
|---|---|
| `cOffscreenEvent`, `cOnscreenEvent` | before and after it's first shown |
| `cLoadedEvent`, `cNotLoadedEvent` | its file is loaded; it has none |
| `cMouseEnterEvent`, `cMouseLeaveEvent` | the pointer comes to it, and leaves it |
| `cMouseDownEvent` | the button is pressed on it |
| `cMouseMovedEvent` | the pointer moves with the button held |
| `cMouseIdleEvent` | the button is held and the pointer rests, each turn of the loop |
| `cMouseUpEvent` | the button is let go, wherever the pointer is; `Flag` picks over it or away from it |
| `cKeyboardEvent` | a key: `Value`'s first letter, or Escape or Return (`Test`) |
| `cTimeEvent` | its clock passes `Time` |
| `cFinishedEvent` | its clock gets to the end, unless it's looping |
| `cTokenEvent` | a message named `MessageData` is sent to it |

### The mouse

The element under the pointer is the last drawn there that is `Enabled`:
children go before their parent, and the last child first. An element's
place is its `Region`, or its rectangle. One hidden (`Shown` false) still
gets the mouse itself, but nothing in it does; the main menu's lit-up
choices are such elements. One disabled lets the mouse through to what is
behind, but not its children's. Only an element that is `Clipping` keeps
the mouse from children outside it.

From the button's press to its release, the element pressed gets
everything. How often `cMouseIdleEvent` comes was up to the computer's
speed (`cShellRuntime.MouseIdle`, `Nutshell.dll`); Reluva has it every
30 ms *(guessed)*. Only the joystick of World 4's solar mirrors uses it. The pointer is the element's `Cursor`, or the runtime's own
for "over something", "over nothing" and "loading".

### Keys

A key goes to the element that has the focus, then to each one around it,
until an event is for it. An editable field takes what is typed, and its
events still hear of it.

A field takes the focus when it is shown, itself or in something around
it, and all of its text is selected, so the first character typed replaces
it; the save page's name box relies on this (`ShowData`, `RunText.dll`
0x1000dd58). Pressing the mouse on a field gives it the focus too. Hidden,
it passes the focus to the next field, or to the root *(from the code)*.

### Clocks

Movies, sounds, and boxes with a `Duration` have a clock. It runs at
`Rate` percent of normal, backwards below 0, until its end. `Looping`
(false unless set) starts it over. A movie's length is its file's.

### Cookies

A title's variables, called cookies, are text by name; the case of a name
doesn't matter (0x10008050). One never set is empty.

### The ship's keypad after a save

The keypad refuses the first code entered after saving, the right one too,
and takes the second. The save page leaves the cookie `result` at `false`,
and the keypad's document (`Comm.k`) uses the same name. This is the
game's own doing, and Reluva keeps it.

## In Reluva

`Runtime` (`src/engines/ishell/game/runtime.h`) is the loop, the loading,
the mouse and the events. It needs only a `Host`: a screen, a clock and a
way to wait. `reluva-tool ishell play` runs a title without a window from
a list of moves, and can print the elements shown, the cookies and each
command as it runs.

Pictures, movies and sounds are loaded at once, and documents at the next
turn of the loop; the original queues pictures too.

## Sources and checks

- **Where the facts come from:** the classes `cShellRuntime`,
  `cShellElement`, `cModel`, `cClock` and `cMedia` of `Nutshell.dll` and
  `RunModel.dll`.
- **How it was checked:** the logos, the main menu, the intro, the credits
  and quitting were played with the game's files.
  `ishell.unit.runtime` checks events, clocks, the mouse and documents
  inside documents on titles made in code.

## Open questions

- What the original does at the very end of a clock that is started
  again there. Reluva lets it finish at once *(inferred)*.

# Star Wars Battlefront: the menus

> **Status:** partial · **Code:** `src/engines/zero/interface/`, `src/engines/zero/swbf/shell.cpp`, `src/engines/zero/swbf/shell_*.cpp` · **Checked on:** English 1.0 · **Confidence:** confirmed unless marked

## Overview

The menus are made, laid out and run by the game's
[scripts](../formats/scripts.md). The program gives them functions, 533 in
all for menus and missions: to make objects on screens, to show screens,
and to ask for or set what the program keeps. The facts are from the
program as it lies in its file.

## How it works

### Objects

A script names an object `screen.within.name`; the first part is its
screen. There are containers, texts, flashy texts, pictures, pictures seen
through another's alpha, and models. Each has a place, a turn, a colour
that multiplies what's within it (0x507dc0), an order (128 unless set, less
is in front) and may have a hot spot for the mouse.

- **Where:** in pixels from what it's in, y down and z towards the player.
  An object right on a screen counts from a share of the screen's size.
- **The eye** sees the screen's plane pixel for pixel, from a distance of
  1.5 times its width. So what's turned looks nearer on one side, as the
  menus' lists do.
- **The mouse** is over a hot spot by where it falls on the object's own
  plane (0x616510).
- **The menus are 800×600**, whatever's set for the missions (0x566db0).
  The part kept clear for televisions' edges is all of the screen: the
  number for it, 1 (0x707110), is never written. So what a script puts
  right at an edge is cut there, such as *Launch* in Galactic Conquest.

### Texts

A line's height and each character's width are the font's by the text's
scale, rounded. A character has a pixel after it, and a tab goes to a
multiple of 8 spaces. A line that's too long breaks at its last space, and
a word that is, anywhere. Texts align left, right or centred, and top,
bottom or centred, in their box.

A flashy text comes in steps (0x6dc120): its bar grows for 0.1 seconds, a
block shows for 0.05 and crosses for 0.05, then the text unrolls for 0.15
and settles for 0.15.

### Screens

There's a stack of screens, a popup over the one that shows and an error
over both. Each is a script's table, and the program calls its functions:

| Function | When |
|---|---|
| `Enter`, `Exit` | It comes or goes; with 1 if forwards |
| `Update` | Each frame, with the seconds |
| `HandleMouse` | The mouse moves, with where |
| `Input_Accept`, `Input_Back`, `Input_GeneralUp` and others | The player does that |
| `Input_KeyDown` | A character is typed |

What's to be done waits in a queue, and one thing leads to the next: a new
screen first has the last one's `Exit` called, then its own `Enter`
(0x559d50). A direction held down repeats after 0.65 seconds and then every
0.15. With a popup open, it alone gets what the player does.

### Keys

| Key | Does |
|---|---|
| Enter, left button | Accept |
| Esc | Start and Back |
| Arrows, W/A/S/D, wheel | Up, down, left, right |
| 1, Space, right button | Misc |
| 2 | Misc2 |
| 3, middle button; 4 | The triggers |
| Backspace, M | Select |

Where a name is typed, Enter comes as a new line (10) *(inferred)*: it's
what the scripts compare with.

The keys of a battle are in [controls.md](controls.md).

### What else the scripts ask for

- **Players:** profiles made, loaded, saved and deleted, each ending in a
  call to `ifs_saveop_…Done` with 1 or `nil`.
- **Options:** game, picture, sound, controls and online, with the
  program's own defaults (0x5672f0) and keys (0x6faca8).
- **Campaigns and conquest:** see [single-player.md](single-player.md).
- **Missions:** `ScriptCB_SetMissionNames` takes a list, and
  `ScriptCB_EnterMission` starts it: then comes the
  [loading screen](loading.md).

## In Reluva

`InterfaceScreens` has the objects and screens, `InterfacePainter` draws
them, and `Shell` puts it together with [films](../formats/movies.md) and
[sounds](../formats/sounds.md). The other functions are in
`swbf/shell_*.cpp`, by what they're about. No menu is written in C++. What
Reluva does otherwise is in
[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** the program's functions, found by the
  names it gives scripts (their table is at 0x6d4aa0), and the scripts that call them.
- **How it was checked:** the menus walked by their scripts, by hand and by
  chance, for errors ([TESTING.md](../TESTING.md)); looked at on a screen.
  Not beside the original's.

## Open questions

- How a text's glow is drawn exactly.
- Whether models turn by the frame or by the time: the program adds the
  same each frame, and Reluva does so 30 times a second.

# SimAnt: its help

> **Status:** done · **Code:** `src/engines/simant/help.cpp` · **Checked against:** the program running in Reluva, and its `SIMANT.HLP` · **Confidence:** confirmed by running it, unless marked

## Overview

The game's manual on screen, `SIMANT.HLP`: 344 topics, on every window,
button and menu, on ants, and a glossary. It's a
[help file of Windows 3.0's](../../../common/winhelp.md#windows-30).

## How it works

The program asks Windows for its help (`WinHelp`, USER's function 171), by
a topic's number or for the contents:

| What the player does | What's asked for |
|---|---|
| F1, or Help in the Window menu | the contents (1:0e2e, 1:5116) |
| Shift+F1 or Delete, then a click on a window or button | the topic with the button's own number, or its window's: that number with its low byte cleared (1:0bc2) |
| The same, then a menu's entry | the topic with the entry's number (1:4fba) |
| `?` in a ribbon bar | the bar's topic, `0x2200` or `0x2300` |
| `?` in the behavior, caste and history windows | the window's topic (1:5ac3) |
| Help in the yellow ant's own menu | `0x10100`, or `0x20100` as the spider, `0x30100` as a new queen (1:8a64) |
| Leaving the game | the help to close (1:00b8) |

What the last three topics are is by their titles in the file; that the
ant's menu reaches them is read from the code, not seen running.

The file's titles have the number after them, as `Map Window (id=0x102)`,
which the player isn't shown.

## In Reluva

`src/engines/simant/help.cpp` shows it in the viewer the other engines use
(`src/graphics/help_viewer.h`), over the game's picture, dimmed. The program
waits meanwhile, so nothing happens to the ants; its music goes on.

- **Links** are underlined, or a frame round a picture: click one, or choose
  it with Tab and press Enter. Back returns.
- **Topics** lists every topic, with the file's own index and a search.
- **A controller** works it too, by buttons that are always the same: the
  D-pad or left stick scrolls and moves between links or tabs, the south
  button (A) reads, east (B) goes back and then closes, north (Y) lists the
  topics, the shoulders turn pages and Start closes. Typing a search needs
  a keyboard.
- **Esc** closes the help from the page it opened at, or any page reached
  from it by links; from the list, it goes back there first.

What opens it can be changed in Game Controls ([controls.md](controls.md));
the keys inside it can't.

A number that isn't in the file opens the contents *(guessed)*.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given,
  and the file.
- The [game-files test](../TESTING.md#the-game-files-test)'s `help` step
  opens it by F1, a ribbon bar's `?`, the menu and the help pointer, follows links and a
  picture, and leaves the game from it.
- **The file** is read whole:
  [winhelp.md](../../../common/winhelp.md#sources-and-checks).

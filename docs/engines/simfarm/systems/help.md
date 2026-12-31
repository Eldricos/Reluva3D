# SimFarm: its help

> **Status:** done · **Code:** shared, `src/emulation/x86/win16_help.cpp` · **Checked against:** the program running in Reluva, and its `WSIMFARM.HLP` · **Confidence:** confirmed by running it, unless marked

## Overview

`WSIMFARM.HLP`, a [help file of Windows 3.1's](../../../common/winhelp.md):
61 topics, on every window, tool and menu, with 47 pictures.

## How it works

| What the player does | What opens |
|---|---|
| F1, or *Help Index* in the Help menu | *Help Contents* |
| Alt+F1 | The topic of the window in front |
| `?` in the *Map* | *Map Window* |

While *Select a Region* is up, F1 does nothing. *Farm Expert*, in the same
menu, is the game's own window and isn't part of this file.

## In Reluva

It's shown over the game's picture, dimmed, as
[every such program's](../../../common/x86/win16-host.md#what-reluva-supports)
is, and is worked by mouse, keyboard or controller as
[SimAnt's](../../simant/systems/help.md#in-reluva). The farm waits
meanwhile; its music goes on.

## Sources and checks

- **Where the facts come from:** running the program, and the file.
- All 61 topics are read and lead somewhere, and all 47 pictures are drawn.
- The [game-files test](../TESTING.md#the-game-files-test)'s `help` step
  opens it each way above, follows a link, goes back, lists the topics, and
  leaves the game from it.

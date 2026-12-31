# SimFarm: its help and manual

> **Status:** done · **Code:** shared, `src/emulation/x86/win16_help.cpp`, `src/image/help_html.cpp` · **Checked against:** the program running in Reluva, and its `WSIMFARM.HLP` · **Confidence:** confirmed by running it, unless marked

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

### The User's Manual

The CD also has the manual to read on the screen, `SIMFARM.MVB`, a
[Multimedia Viewer book](../../../common/winhelp.md#viewer-books) with a
viewer of its own. It isn't part of the game, which never opens it.

- **What it holds:** seven chapters, from *Copyright and Warranty* to *Maxis
  Maxims*, under 113 headings: a tutorial, the reference, real farms and a
  glossary. 22 short pieces of farm lore open from animals in the margins.
- **Its pictures:** 189 bitmaps are named. All but a few are in
  `SIMFARM.VTI`, a ZIP with a password, which Reluva doesn't try to get
  round.
- **In Reluva,** *User's Manual* is among the game's documents in the
  launcher, for a game imported from the CD, and opens in the browser as
  one page: the contents, the text with its links, and the pictures the
  book itself holds. `[Picture]` stands where one of the others goes. The
  farm lore is at the end, as the animals are among the pictures that are
  missing.

## Sources and checks

- **Where the facts come from:** running the program, and the file.
- All 61 topics are read and lead somewhere, and all 47 pictures are drawn.
- **The manual:** its page was looked at in Chromium. Every piece of the
  book's text is there and all 133 links lead somewhere.
- The [game-files test](../TESTING.md#the-game-files-test)'s `help` step
  opens it each way above, follows a link, goes back, lists the topics, and
  leaves the game from it.

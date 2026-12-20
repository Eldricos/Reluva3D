# Scooby-Doo! Jinx at the Sphinx: the puzzles and games

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scenes.cpp`, `src/engines/scoobydoo/game/screens.cpp`, `src/engines/scoobydoo/pages/scene_page.cpp` · **Checked against:** `Scooby.exe`'s code and the GSP CD's `Mummy.mms` · **Confidence:** from the code unless marked

## Overview

Six places are puzzles or games played on a screen of their own, with
no gang in them: the Sphinx's door, the bottle game at the pizzeria's
soda fountain, the prize machine, the rug game, the pulley puzzle at the
dock and the mini computer. Each names an `ActivityScene`
([mms-classes.md](../formats/mms-classes.md#activityscene-10-bytes-7-entries)):
its background, its music, its buttons and the place it goes back to.
The stage makes each as it makes any place (0x4027c0).

So far Reluva plays the Sphinx's door. The others play only in the
hosted game ([running.md](running.md)).

## How it works

### What every puzzle shares

A puzzle sets the music its `ActivityScene` names, looping, in place of
the place's; one naming none stops it (0x439104, 0x43cb90). Its buttons
are `ThreeStateButton`s, as the board's are
([screens.md](screens.md#buttons)). Leaving goes back to the place its
`ActivityScene` names, by the stage's slot 0x6c, as an exit does
([scripts.md](scripts.md)).

### The Sphinx's door

Place 32, `SceneSphinxDoorPuzzle`, made at 0x403216 and read from
`theSphinxDoorPuzzleScene` by 0x45b5b0
([mms-classes.md](../formats/mms-classes.md#sphinxdoorpuzzlescene-36-bytes-1-entry)).
At the Sphinx's rear, a click on the hieroglyphs with the Poinsettia
Stone, item 11, held runs `theSphinxRearSequenceHieroglyphClickWithPoinsetta`,
whose step 9 goes to place 32.

The level, variable 3, picks a row of `sdpLevels`: ten groups of
symbols, the wall's places, and the Rosetta stone (0x45b6a1).

- **The groups drawn.** On the first visit, flag 32 clear, the stone's
  count of the ten groups (3, 4 or 5 by level) are drawn at random, none
  twice, kept in the save's hieroglyphs, and flag 32 is set
  (0x45b684 to 0x45b7f2). Later visits use the kept ones.
- **The wall.** The kept groups are put at the wall's places in a new
  random order each time the puzzle is set up (0x45b8f7). Each is a
  button at depth 201, with the arrow cursor, 100.
- **The stone.** It shows the kept groups in the order drawn, at depth
  301, each at the stone's point plus its offset (0x45b1b6). That is the
  order to press them in.
- **Coming in.** The first line, 988, plays; once it ends the second,
  989; then the player plays (0x45c0fa, 0x45c14a).
- **The pointer coming over a group** plays the rollover sound, 1273
  (0x45beae).
- **A press** (0x45c4d0) compares the group's number with the stone's
  next. A right one plays 1272 and stays down (0x45c524, 0x45b520).
  Pressing turns the button off, its byte at +0x28 set to 0 (0x45b57d),
  so it takes no more clicks till the groups are let go. A wrong one
  plays 1271, says one of the two wrong lines, 1005 or 1006, at random,
  and lets every group go, starting the order over (0x45c559 to
  0x45c5b4, 0x45bde0).
- **All pressed** goes to the next state (0x45c5d8). It sets flag 63,
  the door opened, takes the Poinsettia Stone and goes back to place 33,
  the Sphinx's rear (0x45c680). There flag 63 picks the open door.
- **The jar**, button 6, goes back to place 33 as it is (0x45c660).

## In Reluva

`readDoorPuzzle()` reads the door puzzle, with its `ActivityScene`, for
a level. `DoorPuzzlePlayer` plays it, keeping the flags, the item and
the groups drawn in the scene player it is opened from. On the viewer's
Scenes page, a sequence going to place 32 opens it, with its music; its
sounds play as effects. Leaving goes to place 33's scene, as the game
picks it. Each time the page opens the puzzle it draws a new wall order.

As on the board, the page takes clicks, not the mouse button going down
and up, so a group shows its held picture only once pressed right.
Clicks on the groups before the two lines on coming in have ended are
ignored *(guessed)*: the states that play the lines weren't traced for
clicks.

## Sources and checks

- **The code:** the puzzle's reader (0x45b5b0 to 0x45b9ff), its state's
  click handler (0x45c4d0) and its next states (0x45c660, 0x45c680).
- **The data:** `theSphinxDoorPuzzleScene` and its records in
  `Mummy.mms`, read with `mms-dump`.
- **Drawn on the Scenes page:** the puzzle opened from the Sphinx's rear
  by `theSphinxRearSequenceHieroglyphClickWithPoinsetta` shows its wall,
  its stone and its jar where the game's records put them.
- **Unit tests:** `scoobydoo.unit.scripts`, case *door puzzle*, on
  scripts built in the test.

## Open questions

- Whether the game takes a press while its two lines on coming in play.
- What variable 11 is for: the puzzle reads it as it is set up
  (0x45b69c).
- The other five puzzles, which Reluva doesn't play yet.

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

So far Reluva plays the Sphinx's door and the bottle game. The others
play only in the hosted game ([running.md](running.md)).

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

- **The groups drawn.** On the first visit, the save's scenes seen not
  having place 32, the stone's
  count of the ten groups (3, 4 or 5 by level) are drawn at random, none
  twice, kept in the save's hieroglyphs, and the place is set seen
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

### The bottle game

Place 25, `ScenePizzeriaFountain`, made at 0x402e81 and read from
`thePizzeriaFountainScene` by 0x454280
([mms-classes.md](../formats/mms-classes.md#pizzeriafountainscene-28-bytes-1-entry)).
The pizzeria's exit to it, the soda fountain behind the counter, is
there only while the Turnbuckles are; the first time, its exit sequence
has them tell the gang about it first.

The level, variable 3, picks a row of `pfLevels`: six bottles, the tune
and the whole tune's sound. The tune is 5, 7 and 9 notes long by level.
Six bottles stand on the counter; the background has them, and each
bottle's animation shows nothing till it is struck, its part 137, with
its note (0x454c21). The pointer over a bottle is cursor 102
(0x454173). The music stops: `pfActivityScene` names none.

The game is ten states of `BottleGameStateDescription`, each a small
class, in this order (their tables from 0x4799e0):

| State | On entering | Then |
|---|---|---|
| 0 | Hides the pointer. On the first visit, the save's scenes seen not having place 25, says line 9 (0x454b20) | Once the line ends, or at once, 1 |
| 1 | Plays the whole tune's sound (0x454ba0) | Once it ends, 2 |
| 2 | Strikes the tune's first bottle (0x454c10) | Once no bottle rings, the next, by its number in the list; after the last, 3 (0x454c70) |
| 3 | Shows the pointer (0x454d10) | A bottle clicked is struck: the tune's next goes on, the last to 6; any other to 4 (0x454d30) |
| 4 | Hides the pointer (0x454e20) | Once no bottle rings, 5 (0x454e40) |
| 5 | Says line 11 (0x454e80) | Once it ends, 2: the tune is struck again |
| 6 | Sets variable 21 to 1 if it is 0, the game won; hides the pointer (0x454ed0) | Once no bottle rings, 7 (0x454f20) |
| 7 | Says line 10 (0x454f60) | Once it ends, 9 |
| 8 | Says line 636 or 637, picked at random (0x454fb0) | Once it ends, goes back to place 24 (0x455070) |
| 9 | Goes back to place 24 (0x4550a0) | |

The jar, button 7, goes to state 8 from every other state (0x454bf0,
0x454520, 0x454560, 0x454dfb). An event 6, which no button sends, stops
the line or the sound in the states that wait on one, and so goes on
(0x454560, 0x455050). In states 3, 4, 6 and 9 it leaves at once
(0x454dd7, 0x454520), and while the tune is struck it does nothing
(0x454bf0).

Back at the pizzeria with variable 21 at 1, its sequence for coming in
from the game gives the clue and sets the variable to 2
([sav.md](../formats/sav.md#the-variables)).

## In Reluva

`readDoorPuzzle()` and `readBottleGame()` read the door puzzle and the
bottle game, with their `ActivityScene`s, for a level.
`DoorPuzzlePlayer` plays the door, keeping the flags, the item and
the groups drawn in the scene player it is opened from. On the viewer's
Scenes page, a sequence going to place 32 opens it, with its music; its
sounds play as effects. Leaving goes to place 33's scene, as the game
picks it. Each time the page opens the puzzle it draws a new wall order.

As on the board, the page takes clicks, not the mouse button going down
and up, so a group shows its held picture only once pressed right.
Clicks on the groups before the two lines on coming in have ended are
ignored *(guessed)*: the states that play the lines weren't traced for
clicks.

`BottleGamePlayer` plays the bottle game as its states do, waiting on
each line and note for as long as its sound lasts. A sequence going to
place 25 opens it on the Scenes page, as the pizzeria's exit to the
fountain does; the page's own record of the places seen tells it the
first visit. A bottle is clicked where its animation's first picture
shows when struck *(inferred)*: the game's area for it, from the
animation (0x42fab0), wasn't traced further.

## Sources and checks

- **The code:** the door's reader (0x45b5b0 to 0x45b9ff), its state's
  click handler (0x45c4d0) and its next states (0x45c660, 0x45c680).
  The bottle game's reader (0x454280), its bottles (0x454010) and its
  ten states (0x454b20 to 0x4550a0, by their tables from 0x4799e0).
- **The data:** `theSphinxDoorPuzzleScene`, `thePizzeriaFountainScene`
  and their records in `Mummy.mms`, read with `mms-dump`.
- **Drawn on the Scenes page:** the puzzle opened from the Sphinx's rear
  by `theSphinxRearSequenceHieroglyphClickWithPoinsetta` shows its wall,
  its stone and its jar where the game's records put them. The bottle
  game, opened from the pizzeria's exit, says its line, plays the tune
  and strikes it, and played back at *Spooky* sets variable 21.
- **Unit tests:** `scoobydoo.unit.scripts`, cases *door puzzle* and
  *bottle game*, on scripts built in the test.

## Open questions

- Whether the game takes a press while its two lines on coming in play.
- What variable 11 is for: the puzzle reads it as it is set up
  (0x45b69c).
- What sends the bottle game's event 6, which no button does: perhaps
  the Escape key.
- The bottles' depth, and their area for clicks.
- The other four puzzles, which Reluva doesn't play yet.

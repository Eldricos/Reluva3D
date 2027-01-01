# Battlegammon: the movies, from the logos to the credits

> **Status:** partial · **Code:** `src/engines/director/player/player.cpp` · **Checked against:** the game's files, played in Reluva, and a recording of the original · **Confidence:** inferred unless marked

## Overview

The game is a Director movie of 154 frames, most of which stand still:
each screen is a frame or two that the score stays on until a script goes
elsewhere. Four movies follow each other.

## How it works

### From one movie to the next

1. The program's own movie, the same as `Start.dxr`, plays
   `Battlegammon.dxr`, and ends when that one does.
2. `Battlegammon.dxr` is the game.
3. When a game is won, the scripts go to `Purge.dxr`, one frame, which
   goes straight back to the board in `Battlegammon.dxr` and on to the
   next game. By its name it is there to empty the memory of the
   victory's pictures.
4. The options' exit button goes to `End.dxr`, which asks whether to quit.
   *No* goes back to the options; *yes* shows the credits for 5 seconds,
   and the game ends *(confirmed)*.

After a win the handler that found it is still running when `Purge.dxr`
is entered, and ends there. The frame's own script then goes to the board
and from it to the label the library gives, before anything is drawn. So
it doesn't matter that with the home zone on the left the label it makes
to come back to, `startrGothic`, isn't one: `marker` gives 0, and the
frame that it goes to, the first, is left at once *(inferred)*.

### The game's frames

The stage is 640 x 480. By the labels of `Battlegammon.dxr`'s score:

| Frames | Labels | What |
|---|---|---|
| 1 to 12 | | the logos |
| 14 | | the opening film |
| 16 | `Start` | the three islands |
| 21 | `Option` | the options |
| 35 | `startGothic` | the film to the castle; its end starts a game |
| 36, 39, 42, 45 | `2dGothic`, `2drGothic`, `3dGothic`, `3drGothic` | the castle's board, in its two views, each with the home zone right and left |
| 48 | `backGothic` | the film back |
| 55 to 68 | `startCanyon`... | the same for the canyon |
| 75 to 88 | `startDesert`... | the same for the spaceship |
| 104 | `gameSetup` | the setup page, during a game |
| 120 | `dice animations` | |
| 236 | `gameQuit` | past the last frame |

The boards' labels are the places' files' names
([cfg.md](../formats/cfg.md#the-names)). The library makes them too, and
the scripts go to the one it gives.

The films are 320 x 240 and are stretched to the whole stage.

### Casts

`Battlegammon.dxr` links 10 casts. By their numbers in the score and
scripts: 1 its own, 2 `backGammonAPI`, 3 `All AVI`, 4 `dCAC`, 5 `dFUT`,
6 `dGOL`, 7 `dMAR`, 8 `dSKU`, 9 `Victory`, 10 `Dice`, 11 `dCRY`.

### What it asks of Director

- **Drawing:** 83 of the 126 channels, in four inks
  ([score.md](../../../formats/score.md#a-sprites-record)); 101 film
  loops, up to 70 frames long, nearly all of them pieces dying; two
  transitions.
- **Scripts:** 191 handlers, 11,547 bytes, 10,292 of them in
  `backGammonAPI.cxt`.
- **Commands and functions:** `abs`, `alert`, `chars`, `cursor`, `getAt`,
  `getPos`, `go`, `list`, `marker`, `member`, `new`, `objectP`, `offset`,
  `open`, `play`, `point`, `preloadMember`, `puppetSound`,
  `puppetTransition`, `quit`, `random`, `return`, `sound`, `soundBusy`,
  `ticks`, `unLoad`, `updateStage`, `value`, `voidP`, `xtra`; and
  `the clickLoc`, `clickOn`, `frame`, `frameLabel`, `freeBytes`,
  `mouseDown`, `mouseUp`, `mouseH`, `mouseV`.
- **Input:** the mouse alone. No script reads a key.
- **Two Xtras of Macromedia's:** FileIO's open and save dialogs
  (`setFilterMask`, `displayOpen`, `displaySave`), and MUI's message
  boxes (`alert`), for quitting, doubling and the winner.
- **The rules' library:** its 25 commands ([rules.md](rules.md)).
- **Windows' help,** by `open "WinHelp BG HELP.HLP"`.

### The boards' pieces

Each board has a sprite for every piece. A script moves the sprite to the
place the library gives, or lets the player drag it, then tells the
library where it was put and asks what comes of it: the label to show,
the double, the dice, the pieces hit, the names, scores and message.

A side's film loops stand together in the board's cast. The scripts count
them from the first, which is in channel 82 for one side and 83 for the
other:

| Number | Film |
|---|---|
| +0 | the piece's picture on the tray |
| +1 | the victory, at each of its pieces |
| +2 | a hit piece back on the bar |
| +3 to +7 | five deaths, one of them at random for a hit |

On the spaceship's board channel 83 has members 2 and 12 of `dCRY.cxt`,
in 2-D and in 3-D, where the films begin at 1 and 11. So for the white
crystals each is one too far: a return shows for the victory, a death
for the return, as a recording shows *(confirmed)*, and one death in five
names a member that isn't there, which ends the script *(inferred)*.
Reluva sets it right
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#bugs-fixed)).

### The menus

A button is a sprite with the behaviour `My Button`: it changes its
picture as the mouse comes, presses and leaves, then goes to the label in
its settings, or does the command there. The options' and the setup
page's buttons go round their choices, one with each click.

A board opens in the view and with the home zone last chosen. The board's
button to the main menu asks first whether to leave without saving, once
the player has done something.

## In Reluva

The movies' own scripts are run ([lingo.md](../../../systems/lingo.md)),
from `Battlegammon.dxr` on; `Start.dxr` only leads there. Nothing of the
screens is written in C++ but the rules' library
([rules.md](rules.md#in-reluva)).
`src/engines/director/battlegammon/corrections.h` lists what is set right
in the scores.

## Sources and checks

- **Where the facts come from:** the movies' scores, labels and scripts
  ([score.md](../../../formats/score.md),
  [scripts.md](../../../formats/scripts.md)). The numbers are counts over
  every file.
- **How it was checked:** the menu, the three boards and the setup page
  drawn from the score, then every button on them clicked and all 12
  views opened. Whole games were played to their victory with the mouse
  alone, on each board in each view, with every piece's place compared
  with the rules' after each move
  ([TESTING.md](../TESTING.md#the-game-files-test)), and pictures of the
  films looked at. All but a victory was then compared with a
  [recording](../REVERSE_ENGINEERING.md#the-recording) of the original.

## Open questions

- What `gameQuit` was for.
- What a sprite off the stage in frame 36 was for: its script isn't there.

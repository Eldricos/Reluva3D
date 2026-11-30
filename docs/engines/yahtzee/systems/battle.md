# Ultimate Yahtzee: Battle play

> **Status:** partial · **Code:** `src/engines/yahtzee/` · **Checked against:** English CD game on Windows 95 · **Confidence:** confirmed for two human players

## Overview

Battle opens from the pedestal immediately right of Classic. The setup
dialog enables two player slots. The table has two sets of dice, with
green pips for the first roller and red pips for the second roller.

## How it works

### Rolling and scoring

Each player rolls up to three times. The first player's dice stay in the
top rack while the second player rolls. Clicking a category early with
the green dice in play banks the dice and causes the game to explain
that scoring must wait. Use the cup to finish the first player's turn.

The second player can then roll and score. The game prompts the first
player to select a category with the banked green dice. In the opening
reference round, Player Two scored 17 in Chance with the red dice, then
Player One scored 11 in Chance with the green dice. Player Two rolled
first in the following round. The hand-off dialog disables Undo.

### The Battle Wall

After the second red roll, the wall lowers the green dice into range.
On the third red roll, the thrown dice can move or turn the green dice.
The first player then scores the faces showing after the throw. In a
separate Windows 95 check, the available green Chance score changed
from 22 to 19 after the third red roll.

There are 13 rounds. Each player scores in one category per round.
When both cards are full, the game shows the Battle high scores.
Player Two won the reference match 35 to 31.

## In Reluva

Select the English disc folder containing `YAHTZEE.ID`. The running
executable handles the two sets of dice, the scorecards and the order of
play. The Battle rule and scoring prompts use the game's localized text
and a centered OK dialog with the caption bar, grey face and push
button seen in the Windows 95 recording. The Battle retail checks
dismiss prompts with both the mouse and the keyboard. The hand-off
control's disabled state draws the unavailable Undo button in grey.

The full hosted match ended 78 to 23 for Player One. The executable
displayed both scores and wrote them to `[Battle HighScores]` in
`WINDOWS/YAHTZEE.INI`. In a separate test, the wall lowered after the
second red roll. The third moved green dice and changed their Chance
value from 20 to 21. The green player scored 21 in Three of a Kind.

**File → Save Game** stores the retail `.yat` between rounds. After
saving and relaunching, **File → Load Game** restored 21 for Player One,
28 for Player Two, and Player Two's turn to open the second round.
Player Two then rolled the green dice.

Mr. Dumb rolled and scored 25 in the computer-opponent check. After
Player One scored 17, Mr. Dumb opened the next round with the green
dice and the game returned control to Player One for the red dice.

## Sources and checks

- The English executable and data are listed in the
  [source inventory](../REVERSE_ENGINEERING.md#sources). The Battle
  topic in `YAHTZEE.HLP` describes the wall, turn order and 13 rounds.
- The Windows 95 reference `battle-reference.mp4` shows the two-player
  setup, early score prompt, cup hand-off, alternating lead and final
  high scores. Two waits between actions in round two were cut.

# Ultimate Yahtzee: Pyramid play

> **Status:** partial · **Code:** `src/engines/yahtzee/` · **Checked against:** English CD game on Windows 95 · **Confidence:** confirmed for a complete solo match

## Overview

Pyramid opens from the rightmost pedestal on the title screen. It uses
five four-sided dice on a triangular table. Read the upright number at
the bottom of each visible face.

## How it works

### Rolling and scoring

Lift the cup in the lower-right corner and click it again to roll. Click
a die to move it to the rack along the left wall and keep it on the
next roll. The card has 11 scoring cells. Its upper rows add the values
showing one through four. The game describes a 20-point bonus for an
upper total of at least 35.

The lower rows are Three of a Kind, Four of a Kind, Full House, Lesser
Pyramid, Greater Pyramid, Yahtzee and Hand of Fate. Lesser Pyramid is
the combination of two ones, two twos and a three, worth 15. Greater
Pyramid is two twos, two threes and a four, worth 20. The reference
showed a provisional 20 for Greater Pyramid. Hand of Fate adds all
five dice and accepts every roll.

The original scorecard tooltip and the opening Windows 95 roll both
showed 25 for Full House. The separate Windows Help topic lists 10.
The Yahtzee scorecard tooltip lists 50 and the Help topic lists 25.

## In Reluva

Select the English disc folder containing `YAHTZEE.ID`. If the disc is
absent, **Back** returns to the title screen. The existing retail host
renders the tetrahedral dice and runs the original scoring. The hosted
solo match filled all 11 cells and ended on the Pyramid high-score
screen with 50. The game wrote that score to `[Pyramid HighScores]`
in `WINDOWS/YAHTZEE.INI`. In a separate run, the Lesser Pyramid row
offered and accepted 15 points.

At a hand-off, **Undo** restores the provisional scores. **File → Save
Game** writes a retail `.yat` file to the Reluva save folder. **File →
Load Game** restores the scorecards and current player.

## Sources and checks

- The English executable and data are listed in the
  [source inventory](../REVERSE_ENGINEERING.md#sources). The English
  disc includes `ENGLISH/EPYRAM8.RLE`. The Pyramid topic in
  `YAHTZEE.HLP` explains how to read the dice and gives the combinations
  and bonus threshold. The live scorecard provides the scoring checks.
- The Windows 95 recording `pyramid-reference.mp4` covers setup and the
  full 11-turn solo match. It shows the provisional Full House value and
  the end-of-match score of 10. The hosted run committed a Full House
  for 25 and verified both the final board and the high-score screen.
- In the hosted two-player check, a die stayed in the rack through a
  reroll. Undo restored the provisional 15 in Hand of Fate. Player One
  scored 9 in Threes and saved after the hand-off. Loading after a
  relaunch restored Player Two's turn, and Player One still had 9 in
  Threes after the next hand-off.

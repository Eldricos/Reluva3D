# Ultimate Yahtzee: Triple play

> **Status:** partial · **Code:** `src/engines/yahtzee/` · **Checked against:** English CD game on Windows 95 · **Confidence:** confirmed for a complete solo match

## Overview

The Triple pedestal sits immediately left of Classic on the title screen.
The game checks for the CD before showing player setup. Triple uses the
same dice and scoring categories as Classic, with three slots per
category on each player's scorecard.

## How it works

### Scoring columns

The card displays ×1, ×2 and ×3 columns for both the upper and lower
sections. When a player rolls 19 for Chance, the empty Chance cells show
19, 38 and 57. Clicking the ×3 cell commits 57, ends the turn and leaves
the other two Chance cells available on later turns. A player can also
commit zero to an empty cell.

The solo reference match filled all 13 categories in each column over
39 turns. The upper totals were 2, 52 and 78, and the lower totals were
49, 56 and 57. The grand total of 294 appeared on the high-score screen
and on the finished board after closing it.

## In Reluva

Use the English disc tree containing `YAHTZEE.ID`. `yahtzee.cpp` mounts
this tree and `host.cpp` passes it to the running executable as the CD
drive. If the game asks for the CD, choose **Back** to return to the
title screen.

The running executable calculates and commits each score. The hosted
solo match filled all 39 cells. Its upper totals were 4, 38 and 42, and
its lower totals were 12, 36 and 57. The grand total of 189 appeared on
the finished board and the Triple high-score screen. The game wrote it to
`[Triple HighScores]` in `WINDOWS/YAHTZEE.INI`.

**Undo** at a hand-off between human players restores the previous
player's provisional scores in all three columns. **File → Save Game**
writes the retail `.yat` file to the Reluva save folder. **File → Load
Game** restores the active player and the committed score columns.

## Sources and checks

- The game data and executable are the English release in the
  [source inventory](../REVERSE_ENGINEERING.md#sources). The Windows 95
  recording `triple-reference.mp4` covers player setup through the solo
  match. The ×3, ×2 and ×1 Chance scores are committed around 0:54,
  1:31 and 2:12. The high-score screen appears around 2:54.
- The hosted file trace shows the game looking for `D:\YAHTZEE.ID`.
  Without the disc, the executable shows string resource `0x62f`
  through `MessageBoxA`. Returning Cancel takes it back to the title.
- The two-player hosted run undid 54 in ×3 Chance, committed 36 in ×2
  Chance and saved after the hand-off. Loading after relaunch restored
  Player Two's turn. Play continued, and Player One's card still held
  36 in ×2 Chance on the following turn.

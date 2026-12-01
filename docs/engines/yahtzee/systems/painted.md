# Ultimate Yahtzee: Painted play

> **Status:** partial · **Code:** `src/engines/yahtzee/` · **Checked against:** English CD game on Windows 95 · **Confidence:** confirmed for a complete solo match

## Overview

Painted opens from the leftmost pedestal on the title screen. It uses
five dice with coloured faces, a yellow cup and a red rack. Both the
number and the colour on each upturned face can affect its score.

## How it works

### Rolling and scoring

Click the cup in the lower-right corner, then click the raised cup to
roll. Each die kept in the rack retains its number and colour through the
next roll. The roll counter is in the lower-left corner.

The card has 20 scoring cells. Its upper section has six number rows.
The middle section has five colour rows for blue, red, purple, green
and yellow. Each row sums the numbers on all dice showing that colour.
The Windows 95 reference rolled a blue six and a blue four, showing 10
in the blue row. The score became permanent when that row was selected.

The lower section has nine categories. Four of a Color scores the sum
of all five dice when at least four show the same colour. Painted House
scores 25 for three dice of one colour and two of another. Rainbow scores
35 for five different colours and Flush scores 45 for five of the same
colour. Palette adds all five dice in any combination. The game's Help
also describes a 25-point bonus for reaching 75 in the middle section.

After the last selection, the game shows the Painted high scores. Closing
them returns to the finished board. The reference run scored 8 in the
upper section, 19 in the middle and 19 in Palette, for a total of 46.

## In Reluva

The hosted executable renders the table, calculates the scores and
keeps the scorecard. `src/engines/yahtzee/host.cpp` loads the game's
Windows modules and maps the disc, and `src/engines/yahtzee/gdi.cpp`
draws the scorecard text through the Win32 drawing calls.

Select the English disc folder containing `YAHTZEE.ID`. Without the
disc, **Back** dismisses the disc prompt and returns to the title screen.

The hosted solo match finished with 25 in the upper section, 29 in the
middle and 23 in Palette, for 77 overall. The game displayed 77 on the
Painted high-score screen and wrote it to `[Painted HighScores]` in
`WINDOWS/YAHTZEE.INI`. Another roll during that match showed 18 in Four
of a Color, from four yellow dice and one blue die.

**Undo** at a human hand-off returns the score to provisional. **File →
Save Game** writes the retail `.yat` file to the save folder, and
**File → Load Game** restores the saved scorecard and active player.

## Sources and checks

- The English executable and data are listed in the
  [source inventory](../REVERSE_ENGINEERING.md#sources). The original
  **Help → Yahtzee Rules → Painted Yahtzee** topic in `YAHTZEE.HLP`
  describes the colour rows, combinations and middle bonus. The
  256-colour English data includes `ENGLISH/EPAINT8.RLE` and
  `SCRIPTS/PAINTED2.RWX`.
- The Windows 95 capture `painted-reference.mp4` records the full
  solo match. The opening blue row is scored around 1:17. A later
  roll shows a provisional 35 for Rainbow, and the high-score table
  appears around 2:50.
- In a hosted match with two human players, a held green five carried
  into the next roll and contributed to 7 in the green row. Undo
  restored the provisional values after 11 had been scored in yellow.
  The player committed 7 in green and saved after the turn hand-off.
  Loading in a new process restored Player Two's turn. Player One's
  next turn still showed 7 in green.

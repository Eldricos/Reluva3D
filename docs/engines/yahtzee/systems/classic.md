# Ultimate Yahtzee: Classic play

> **Status:** partial · **Checked against:** English CD game on Windows 95 · **Confidence:** confirmed for solo play and a match against Mr. Dumb

## Overview

Classic opens from the central pedestal on the title screen. The player
dialog has four slots. A slot can hold a named human player, a computer
opponent, or no player. The reference match used Player One and Mr. Dumb.

## How it works

### Rolling and keeping dice

Click the cup in the lower-left corner to bring it onto the table. Click
the raised cup to tip it and roll. The roll number on the plaque advances
and the scorecard shows provisional values. Clicking a die on the table
moves it to the rack, where it stays through the next roll. The first turn
of the reference match kept a five, rerolled the other dice and scored a
full house for 25.

### Scoring and hand-off

Clicking a score cell commits the score and ends the turn. An empty
category can be scored for zero. The computer opponent takes its turn
automatically after the hand-off. The dialog to resume play after the
computer's turn names the next human player and waits for OK.

After both players filled their cards, the game showed the Classic high
scores, with Mr. Dumb at 208 and Player One at 89. Closing the high
scores returned to the finished board. **File → Exit** asked for
confirmation, played the credits and returned to the Windows desktop.

## In Reluva

The hosted title screen opens the original player setup dialog. Reluva
handles its Win32 controls and passes selection changes to the game.
The game supplies the names, computer opponents and artwork. Focus a
player field and press Up or Down to select an entry. Confirming the
players opens the Classic table. Click the cup in the lower-left corner
and then click it on the table to roll. The executable calculates the
scorecard values and runs the computer player's turn. At the end of the
match, it displays the high scores and saves them to the game's INI.
**File → High Scores** opens the saved table again.

The scorecard and high-score screen draw Reluva's bitmap glyphs at the
guest's requested font size. At Classic's usual size, the score digits
have single-pixel strokes, ten-pixel caps, and equal seven-pixel
advances. Player names use proportional advances. GDI measures and
draws with the same metrics, so the guest can center values in their cells.

**File → Save Game** writes the retail game's `.yat` format into the
Reluva save folder. Start Classic and choose **File → Load Game** to
resume after relaunch. At a hand-off between human players, **Undo**
returns control to the previous player and restores the provisional
scorecard. **File → Exit** asks whether to keep playing or quit and uses
the retail caption from string resource `0x613` in the selected language.

## Sources and checks

- **Where the facts come from.** The English executable recorded in
  [the source inventory](../REVERSE_ENGINEERING.md#sources), installed
  with the original setup from the reconstructed CD.
- **Player setup in Reluva.** Dialog resource 376 (`0x178`) supplies
  the four editable combo boxes, OK and Cancel, labels and image slots.
  MFC also loads its matching initialization resource to populate the
  controls. In the hosted run, a mouse click opened the dialog and the
  arrow keys selected Mr. Dumb in the second slot. Confirming the
  dialog wrote the player choices to the save folder and displayed the
  Classic table. A relaunch restored both choices. Clicking the cup
  moved it from the lower-left corner onto the table.
- **Rolling and computer turns in Reluva.** The executable recenters
  the pointer as it captures the mouse (`0x407c60`). Its mouse-move
  handler (`0x410d50`) uses the move to the centre to make the raised cup
  ready for the next click. Reluva queues that move when the guest calls
  `SetCursorPos`. While the pointer is clipped, host mouse movement
  follows the guest pointer's position, including its recentering
  between movements (`0x410e69`). The retail check exercises capture,
  motion and release around a Classic roll. The computer turn registers
  a Win32 window timer (`0x40f765`, `0x40f7a5`). Reluva supplies
  `WM_TIMER` during idle message retrieval and lets the game run its own
  computer player.
- **Turn dialog.** The English executable uses extended dialog resource
  416 (`0x1a0`) for the prompt that names the next player and shows OK
  and Undo. Reluva saves the table before the frame or any control in
  the prompt paints, then restores the covered pixels when it closes.
  The two-player retail check verifies that the prompt is gone before
  sending any further input.
- **High scores in Reluva.** The background is a Windows control with
  child controls for the names and scores. Reluva repaints those children
  after the background and presents the frame after the queued paints
  finish. The animated icon uses the palette built from
  bitmap resource 403 (`0x193`). The game uses the fixed colour count
  from `GetDeviceCaps` (`0x41cfe4`) to reserve the two ends of the palette
  and fill the middle from the bitmap. The two-player match wrote 189 and
  69 to `[Classic HighScores]` in `WINDOWS/YAHTZEE.INI`.
- **Scorecard text.** A hosted Classic trace showed `CreateFontA` with
  a height of −14 and a width of zero, returning to
  `YAHTZEE.EXE+0x236bd`. The Windows 95 Classic and Battle roll
  captures show tall, narrow numerals with thin strokes. Reluva uses
  its own glyphs drawn at that scale, with a plain zero and a narrow
  one. The retail checks read back numbers from the live scorecards
  and the final high-score screens.
- **Saving and loading.** The game asks MFC for the Windows
  `GetSaveFileNameA` and `GetOpenFileNameA` dialogs. Reluva provides a
  file picker in the save folder. The retail executable writes and reads
  the save through its usual file APIs.
- **How it was checked.** The `classic-match.mp4` reference recording
  covers player selection, the first two-roll turn, both players filling
  their cards and the final high scores. Exit and the credits were
  checked in the same VM after the recording ended.

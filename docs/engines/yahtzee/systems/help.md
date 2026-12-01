# Ultimate Yahtzee: Windows Help

> **Status:** partial · **Checked against:** English CD game on Windows 95 and in Reluva · **Confidence:** confirmed

## Overview

The editions include their rules and menu reference in `YAHTZEE.HLP`,
`FYAHTZEE.HLP`, or `DYAHTZEE.HLP`.

## How it works

From a game table, **Help → Yahtzee Rules** opens the Windows 95 Help
Topics window for `YAHTZEE.HLP`. Its contents group the menu commands
and the rules. The rules include the basics and a topic for each of the
five modes. The topic window has **Contents**, **Index**, and **Find**
tabs.

## In Reluva

The Help menu item and **F1** open Reluva's shared topic viewer.
The tabs, navigation buttons, keyboard hints, search prompts and print
feedback use the selected English, French or German edition's language.
**Contents** uses the game's companion `YAHTZEE.CNT` for the Menus and
Yahtzee Rules groups. Use **Right** to expand a group or enter its first
child, and **Left** to collapse it or move to its parent. With only the
HLP available, Contents lists the topics by title.

**Index** filters the game's own keywords as you type. **Find** searches
topic titles and text for all typed terms. Both ignore case for accented
letters, so `É` matches `é`. In either tab,
use the arrow keys and **Enter** or click a result to read it.
**Ctrl+Tab** cycles the tabs. **Ctrl+I** opens Index and **Ctrl+F**
opens Find. **Ctrl+A** selects the current query so it can be replaced.

Click an underlined link, or use **Tab** and **Enter**, to follow it.
Long topics and lists have a draggable scrollbar. **Back** restores the
previous page and scroll position. **Topics** returns to the browser
and **Close** returns to the table. **Esc** returns to the browser or
closes it.

**Save for Print** or **Ctrl+P** exports the whole topic as standalone
UTF-8 HTML, including accented text and illustrations. The confirmation
shows the saved path, such as `help-classic-yahtzee-25.html` in the
game's save folder.
Open the file in a browser and choose **Print**. **Done** or **Esc**
returns to the same place in the topic. A failed export shows the
destination and an error in the same dialog.

The original game's calls request `WinHelpA` with `HELP_FINDER` (`0x0B`)
and `C:\YAHTZEE.HLP`. Reluva looks in the game folder and can fall back
to the data CD root. Most of the English file's title records are empty.
For those topics, it uses the first line of the retail text as the label.

## Sources and checks

- **Windows 95.** `vm-rules.png` shows the Help Topics window opened
  from Classic. `vm-contents.png` shows the expanded Yahtzee Rules
  section with all six rules topics. `vm-classic.png` shows the Classic
  rules with their first illustration.
- **Hosted API calls.** The retail Help menu and F1 both requested
  `HELP_FINDER` on `C:\YAHTZEE.HLP` in the Win32 stand-in.
- **File.** The English `YAHTZEE.HLP` on the supplied disc has 29 topic
  records and 13 keyword entries. The first topic contains links to the
  rules. All ten local targets in the supplied contents file resolve
  through `|CONTEXT`. The rule illustrations use a mix of DIBs and WMFs with
  bitmap records. [Windows Help reader](../../../common/winhelp.md)

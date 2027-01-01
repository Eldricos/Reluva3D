# LEGO Chess: the certificates

> **Status:** done · **Code:** `src/engines/legochess/host/certificates.cpp`, `src/emulation/x86/win32_printing.cpp` · **Checked against:** the program running in Reluva, and its code · **Confidence:** confirmed unless marked

## Overview

The scrapbook in the throne room has a page for each award a player has
won, and prints it as a certificate with the player's name. Reluva keeps
the page as a picture in place of printing it.

## How it works

- **The awards** (0x415360): the Western story's, the Pirates story's and
  the King's, for the tutorial's three books
  ([tutorial.md](tutorial.md#marks-and-crowns)). Each has its page once
  won, by a number in the player's file
  ([lcs.md](../formats/lcs.md#the-player)).
- **A click on the page's picture** asks *Print award?* (0x411180), and
  the tick prints it (0x423530) on the first printer `EnumPrintersA`
  lists. With no printer nothing happens, and nothing is said.
- **The page:** the award's picture from `menus/scrapbook/certificates`,
  the text in Arial at 20 points, centred line by line, and the seal. It
  takes its measures from the printer's page, with margins of an eighth
  of its width and a 64th of its height.

## In Reluva

- **The printer** is one of the emulator's, whose pages are pictures
  ([windows.md](../../../common/x86/windows.md)): A4 at 150 dots an inch,
  1240 by 1754. Arial is drawn as Liberation Sans, which has its widths.
- **The certificate** is a PNG, `certificate-1.png` and so on, the first
  number free, in `certificates` in the game's save folder: *Open Save
  Folder* in the launcher leads to it, and a backup takes it along.
- `reluva-tool legochess run -save <folder>` puts them in that folder.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses
  above.
- **How it was checked:** the three certificates printed and looked at,
  from a player's file with the awards' numbers set by hand; the Western
  one in `reluva` too. Each award has been won by playing, the King's with
  most of the tutorial marked done by hand; the Pirates one was printed
  after it.
- `legochess.unit.certificates`, and the `printer` case of
  `common.unit.windows_more`.

## Open questions

- How the page looked on paper: none has been seen.

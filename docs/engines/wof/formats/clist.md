# Wheel of Fortune: champions (`CLIST.DAT`)

> **Status:** decoded · **Checked on:** a list with two champions, and ones the original wrote · **Confidence:** confirmed

## Overview

The list of past winners. The game makes the file when it first has
something to save; without it, the list starts empty.

## Layout

All numbers are little-endian. The file is 162 bytes: all ten places are
always written.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How many places are used, 0 to 10 |
| 2 | 16 each | Ten places |

### A place

| Offset | Size | Field |
|---|---|---|
| 0 | 10 | The name, ended by a 0 if it's shorter than 10; what follows the 0 is left over from other names |
| 10 | 2 | Visits: how many games they've won |
| 12 | 4 | Their winnings from all of those |

Places are in order of winnings, the most first.

## In Reluva

`src/engines/wof/formats/champions.cpp` reads and writes it. A list that says
it has more than ten, or is cut short, is refused. What the original leaves
after a name isn't kept: Reluva writes zeros there. `reluva-tool wof champions`
lists them, and the data viewer's Champions page shows them.

## Sources and checks

- **Where the facts come from:** the code that reads and writes it
  (`0x4460`, `0x493a`), compared with the file.
- **How it was checked:** a champion won in the original was saved in the
  place, and with the visits and winnings, expected.
- How the list is kept: [champions.md](../systems/champions.md).

# Star Trek: Birth of the Federation: the system screen

> **Status:** partial · **Code:** `src/engines/botf/ui/system_screen.cpp`, `src/engines/botf/game/production.cpp` · **Checked against:** screenshots of the English retail game: Sol at a new game's first turn, and Xerxes, a colony, at a second game's eleventh, as the Federation · **Confidence:** confirmed unless marked

## Overview

One of the player's systems: what its people make, what it builds, and a
tab for each part of running it (Production, Energy, Build List,
Shipbuilding, Structures). The game menu's top right button opens it
([screens.md](screens.md#the-game-menu)): the selected system if the
player holds it, else the home system. Each empire has its own layout,
`?solars.wdf` by its letter (`hsolars.wdf` for the Federation), and the
selected system's strip, the galaxy screen's, runs along its foot
([galaxy-screen.md](galaxy-screen.md#the-strip)). Reluva draws the frame,
the system's figures, its build queue's first item and the Production
tab; the other tabs and the buttons are to come.

## How it works

### The layout

`hsolars.wdf`'s widgets, by their place and pictures (background
`hs_scrn.tga`):

| Widget | Place | What |
|---|---|---|
| 2001 | 29, 6 | Summary (`hs_sum0`) |
| 2002, 2005, 2004, 2007, 2003 | 29, 78 to 194, every 29 | the tabs: Production, Energy, Build List, Shipbuilding, Structures; the one shown lit |
| 2054 | 240, 7 | Systems, which opens 2041's `system.mnu` (not shown) |
| 2036 | 385, 5, 300x30 | the title: "SOL SYSTEM", in `human28.fnt` |
| 2037 | 29, 40 | the turn: "TURN 1", in `human28.fnt` |
| 2038 | 171, 0, 443x454 | the tab's panel (Production's `hlabor.wdf`) |
| 2043 | 15, 230 | "SYSTEM INFO", in `human20.fnt` |
| 2020, 2046, 2021 ... 2017 | 28, 275 to 425 | the system's figures, a line each ([below](#the-systems-figures)); 2035, above them, is empty on both screenshots |
| 2045 | 633, 36 | "BUILD QUEUE" |
| 2010 | 639, 74, 120x100 | what's being built: its picture |
| 2009, 2056 | 619, 187 and 619, 231 | Buy and Build |
| 2031, 2030 | 629, 208 and 680, 230 | "GENERATED CREDITS" (building trade goods); the build mode, "MANUAL" |
| 2051, 2052, 2053, 2055 | 620, 260 to 392, every 44 | the queue's four slots, 152x38 |
| 2012 | 7, 459, 786x134 | the strip: the galaxy screen's place 1014 too |

The title is in (255, 150, 16); the rest is in the empire's galaxy screen
colours ([galaxy-screen.md](galaxy-screen.md#the-other-empires)): the
labels' (247, 121, 33) for "SYSTEM INFO", the figures' names, the morale
and "MANUAL"; the figures' (173, 227, 115) for the figures, who lives
there and "GENERATED CREDITS"; the turn's blue (24, 101, 189) for the
turn, the tab's rows and the queue's items. "BUILD QUEUE" and "PRODUCTION
SUMMARY" are in "SYSTEM INFO"'s `human20.fnt`, though their boxes name
`human15.fnt`. The figures and the rows' outputs end 6 pixels short of
their boxes' right edges. The words are `lexicon.dic`'s, found by their
text ([formats/lexicon.md](../formats/lexicon.md)).

Three buttons are dimmed, as buttons that can't be used: Systems when the
player holds one system (Sol's), Buy while building trade goods (both),
and Shipbuilding in a system without a building that builds ships
(Xerxes'; Sol has the Starfleet Shipyard, whose output reads " Builds
Ships").

### The system's figures

From the top: MORALE and its level, in the labels' colour; who lives
there ("HUMANS"); then CREDITS, FOOD, INDUSTRY, ENERGY, INTELLIGENCE and
RESEARCH, each with its figure at the right. Food and energy are signed,
what's made less what's eaten and used: Sol's "+47" is its 357 food less
its 310 people, "+210" its 265 energy less the 55 its shipyard and
dilithium refinery use. The morale is "Content" on both screenshots, the
level of 100 by the eight levels' ranges ([formats/tables.md](../formats/tables.md#moralebin-morale-changes));
the save holds 100 for every system seen *(inferred)*.

### The build queue

The first item's picture in 2010 (trade goods' `tg.tga`, 120x100) and in
the first slot its small one (`tg_30.tga`, 30x30) 3 pixels in from the
slot's corner, with its name 39 pixels in and 3 down: "Trade Goods"; an
empty slot shows `mt_30.tga`, an empty frame, and "empty". A building's
pictures are its `edifice.bst` picture's name with the same endings, as
every building has them in `stbof.res` *(inferred)*.

### The Production tab

`hlabor.wdf` (background `hs_lbbkg.tga`) has a row for each line of work,
69 pixels apart: food, industry, energy, intelligence, research. Each
row has its buildings' picture (2300, 70, 76: the building's `_60.tga`,
60x50), its text (2301: "10 Type 2 Automated Farms" at the left, "OUTPUT:
357 Food" at the right), a slider (2306, 215, 94, 182x16) and its arrows
(2304, 2305), ids 10 apart row by row. A row is the system's buildings
whose output (`edifice.bst` offset 114) reads " Food", " Industry",
" Energy", " Intel" or " Research"; a line with none shows "No Industry
structures" in the title's colour, its output still at the right, and no
picture, slider or arrows (Xerxes'). Under them, LABOR POOL and its
slider (2351, 2352).

**The sliders.** A slider shows a cell for each building, lit for those
manned (10 people each, the save's workers) and dim for the others; the
labor pool a cell for each 10 people, lit for those manning nothing.
The rows' sliders' pictures (`hs_sld10.tga` and `hs_sld11.tga`, off and
on, for row one, to `hs_sld50.tga` and `hs_sld51.tga` for row five) are
not five colours but five sizes of cells, each picture the whole bar of
them with magenta between: cells 18, 9, 6, 4 and 3 pixels apart (12, 6,
4, 3 and 2 wide). The rows all take the largest size that the most
buildings in any row fit in, and the labor pool the largest its own cells
fit in: Sol's 15 replicators take the 9-pixel size for every row, its 31
workers the 4-pixel size, and Xerxes' 2 farms and 1 worker the 18-pixel
size. Each slider is the size's "on" picture as far as its lit cells go
and the "off" picture on to its last cell's end, cut there: Sol's 31st
worker shows two of its three columns, cut at 31 times 4. Drawn so,
every slider on both screenshots matches to within 4 levels of a colour.

### Production

What the rows and figures show, as the save holds them after a turn
(Xerxes'), and as the first turn's screen works them out, when the save
holds 0 for them ([formats/sav.md](../formats/sav.md#the-galaxy)):

- **A row's output:** its manned buildings' output (`edifice.bst`, by
  the holding empire), with food, industry and energy given 4% and the
  planets' bonuses 5% a step (`planboni.bin`, the energy rows' for desert
  and volcanic worlds, the food rows' for the others), rounded up:
  Sol's 10 farms make 300, its Earth adds 3 steps, so 300 x 1.19 = 357;
  its 15 replicators 225 x 1.04 = 234; its 4 reactors 104, with Mercury's,
  Venus's and Mars's 30 steps, 104 x 2.54 = 264.16, shown 265. Research
  (Sol's 34 from 2 universities) gets nothing. Sol's figures are the only
  first turn seen, and where the 4% comes from isn't known *(inferred)*.
- **Industry:** a system makes 5 at least: Xerxes, with no factories,
  shows 5 among its figures and "OUTPUT: 0 Industry" in its row.
- **Credits:** the first turn's, the empire's credits a turn, all its one
  system's (Sol's 86). After a turn the save holds a figure that rises
  with the system's people (Sol's 76 at 335, Xerxes' 3 at 14), but the
  screen shows more: Xerxes 7, and the Federation's 99 a turn is 20 more
  than its two systems' 79. What the rest is isn't known.
- **Workers:** a tenth of the people; Sol's 310 make 31, all at work.

## In Reluva

`SystemScreen` (`src/engines/botf/ui/system_screen.cpp`) loads the
player's empire's layout and Production panel, `edifice.bst`
(`Buildings`, `formats/buildings.cpp`) and `planboni.bin`
(`PlanetBonuses`, `formats/planet_populations.cpp`), and draws the frame,
the title and turn, the system's figures, the build queue's first item
and the Production tab; `systemProduction()` (`game/production.cpp`)
works out the figures. The engine opens it from the game menu's system
button (`GameState::systemToShow()`), draws the galaxy screen's strip
under it with that system selected, and goes back to the galaxy screen by
the menu's galaxy button; the main menu's Continue goes back to whichever
of the two was shown. The other tabs, the arrows, Buy, Build and Systems
do nothing yet, and the credits after the first turn are the save's
figure, not the screen's ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).
The unit tests cover the tables, the production rules on Sol's first
turn and after a turn (`botf.unit.tables`: "buildings", "production"),
and the sliders' cells (`botf.unit.screens`: "system"); the engine test
opens the screen and goes back.

Drawn so from both saves, the screens above the strip match the
screenshots but for the pointer and Xerxes' credits.

## Sources and checks

- **Where the facts come from:** `hsolars.wdf`, `hlabor.wdf`,
  `edifice.bst`, `edifbnft.bst`, `planboni.bin` and the pictures in the
  English `stbof.res`; the user's screenshots of the system screen's tabs,
  December 2026: Sol at the first turn of a new game (Federation), with its
  save, and Xerxes at the eleventh turn of the second game, with its save.
- **How it was checked:** drawn by Reluva from those saves and compared
  pixel by pixel with the Production screenshots.

## Open questions

- The other tabs: Energy (`hsenergy.wdf`), Build List (`hsolbld.wdf`),
  Shipbuilding, Structures (`hsolcur.wdf`).
- Where the 4% on food, industry and energy comes from, and whether
  intelligence gets anything; whether a planet's bonus needs it to be
  lived on or terraformed.
- The credits after the first turn.
- Where the build mode (manual or automatic) is saved, and the queue's
  other items.
- Which cells the labor pool lights for idle workers: the first or the
  last.

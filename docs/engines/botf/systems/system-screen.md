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
the system's figures, its build queue's first item and its five tabs;
the buttons that change what's built are to come.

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
| 2038 | 171, 0, 443x454 | the tab's panel: Production's `hlabor.wdf`, Energy's `hsenergy.wdf`, Build List's and Shipbuilding's `hsolbld.wdf`, Structures' `hsolcur.wdf`; a click on a tab shows its panel |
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
every building has them in `stbof.res` *(inferred)*; a ship's are its
model's with `i_` before it and no `_` before the size (the Scout's
`i_rl2120.tga` and `i_rl230.tga`), the sizes `stbof.res` has for every
ship *(inferred)*.

The queue is saved with the system ([sav.md](../formats/sav.md#the-galaxy)):
up to four items, each a building or ship and how many, the first the
one being built, trade goods when nothing else is queued. Harrakis's
"4 Mark I Fabricators" in the third tutorial, 2 left in the fourth, show
an item counts more than one of a kind *(inferred)*.

How the player adds to it isn't seen: the Build List's panel has no
button, so Build (2056, `?s_buld0.tga`, beside the build mode) adding
the row chosen is a guess *(guessed)*, as is a click on a queued item
taking it off *(guessed)*. In Reluva, Build adds one of the row chosen:
to the last item if it's the same, in place of trade goods if they're
all the queue holds, and not with four items queued; a click on an item
takes it off, and trade goods are left if it was the last. When the
first item changes, the system builds the new one, not bought, in its
own fields and its economy order. An item of more than one shows its
count before its name, "2 Mark I Fabricator" *(guessed)*.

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

### The Energy tab

`hsenergy.wdf` (background `hs_enbkg.tga`): "ENERGY MANAGEMENT" (2400, in
the headings' font), then two rows of seven buildings, Special (2401,
pictures 2410 to 2416, every 50 pixels from 80, 90, and their figures
2420 to 2426 below) and Defense (2402, 2430 to 2436 and 2440 to 2446, from
80, 185), and at the foot "Energy" (2406, in the labels' colour) and its
slider (2405, 206, 390). A picture with a slider beside it and its arrows
(2464, 2404, 2460, 2461) and a third heading (2403) are empty on both
screenshots.

- **The rows:** each building that uses energy (`edifice.bst` offset 124),
  in the save's order: its picture's `_30.tga` and below it the energy it
  uses, in the figures' colour if it's switched on and red (255, 0, 0)
  with its picture at half brightness if not: Sol's Dilithium Refinery 30
  and Starfleet Shipyard 25 on, its Subspace Scanner 50 off. All three
  are under Defense, as all three are in the defense category (offset
  117); which buildings go under Special isn't known, and Reluva puts the
  other categories' there *(guessed)*.
- **The slider:** a cell for each 10 energy the system makes, lit for
  those its buildings don't use, in the cell sizes and pictures of the
  Production tab's sliders ([above](#the-production-tab)): Sol's 265
  energy show 26 cells 6 pixels apart, the first 21 lit for the 210 left
  after its buildings' 55. Xerxes makes none and shows none.

### The Build List tab

`hsolbld.wdf` (background `hs_bbkg.tga`): "BUILD LIST" (2216), a list of
what the system can build (2201, 66, 63, 325x176) and the chosen item's
picture (2202, 16, 269, 170x142, under the frame 2212) and details (2208,
212, 267, 205x153). Shipbuilding shows the same panel, "SHIP LIST", with
the ships.

- **The list:** a row every 16 pixels from its top, the text 5 pixels in
  and the turns 270: first the headings, "STRUCTURES" in the title's
  colour and "TURNS" in the rows' purple (99, 77, 181); then a row for
  each choice, the chosen one in the title's colour. Ten rows fit; its
  scroll bar and arrows (2215, 2039, 2040) aren't shown while they're
  enough (Xerxes' ten), and Reluva shows them when they aren't, a guess.
- **What's listed:** from the empire's buildings it may build, in the
  save's research entry ([formats/sav.md](../formats/sav.md#research)),
  and the system's main lines (systInfo 0x2F8), in this order:
  1. An upgrade for each main line whose next building, the one whose
     "upgrade of" (`edifice.bst` offset 82) is the system's, the empire
     may build: "Upgrade to Type 2 Automated Farm" for Xerxes' 2 Type 1
     farms, costing the difference for each, 2 x (165 - 60) = 210.
  2. Each main line's building, in the Production tab's order: the
     system's own (Sol's Type 2s, Xerxes' Type 1 farm), or, where it has
     none, the level 1 building the empire's line upgrades from (Xerxes'
     Type 1 replicator, reactor, databank and university, though the
     Federation may build the Type 2s) *(inferred)*.
  3. The other buildings the empire may build, by name, leaving out trade
     goods (output type 4, the queue's own item) and those the system
     can't have: one it has of those limited to one a system (Sol's
     shipyard, refinery and scanner), one the empire has anywhere of
     those limited to one an empire, those whose residents (offset 104)
     don't include the system's people (the minor races' buildings), Wind
     Turbines without a barren planet (offset 113, a planet type), the
     Dilithium Refinery without dilithium (113 is 11) *(inferred)*, and
     the Basic Shipyard, which every race may build, as the empire may
     build its own that does the same (the Starfleet Shipyard)
     *(inferred)*. A building needing a home system (offset 112 0) is
     listed only there; the other system statuses, minor races'
     memberships, aren't worked out.
- **The turns:** the cost over the system's industry, rounded up: Sol's
  165 and 270 over 234 take 1 and 2, Xerxes' 210 over 5 take 42, its
  Starfleet Shipyard's 500 take 100. Martial Law, which costs nothing,
  takes 5 on both *(inferred)*.
- **The details:** the building's `170.tga` picture (`gsf4170.tga`, 170x142),
  whose top left pixel's colour is left out wherever it is, showing the
  panel behind (the farm's dark grey, the colony ship's black), then
  lines 17 pixels apart from the box's top, figures ending 6 pixels short
  of its right edge in the figures' colour. A building's are in the
  labels' colour: its name, "+30 Food" (one's output and wording),
  "Industry Build Cost 165", "Population Maintenance Cost 10". An
  upgrade's are in the title's colour: "Upgrade 2 Type 1 Automated Farms
  to Type 2 Automated Farms", wrapped, "Total Increase +10  Food", "Unit
  Increase 25 to 30  Food" (a space more before the wording), the new
  buildings' "Population Maintenance Cost 20", and "Industry Build Cost
  210".

A click on a row chooses it.

### The Shipbuilding tab

The ship classes of the system's empire whose technology levels
(`shiptech.sst`) it has, but outposts, starbases and monsters, which
aren't built in a shipyard, and a class whose successor it also knows
*(inferred)*; by name, with their turns as the buildings': Sol's Colony
Ship 6 (1,210 over 234), Destroyer 7, Science Vessel 3 and Troop
Transport 5. A system without a building that builds ships has none,
and the tab's button is dimmed. The details, in the labels' colour:
"Edward Class Colony Ship" (`lexicon.dic`'s "%s1 Class %2"), what the
role is for ("For colonization and terraforming"), "Industry Build Cost
1210", "Hit Points / Shields 55 / 70", "No beam weapons", "No torpedoes",
"Gal. Range/Gal. Speed Medium/1" and "Maintenance Cost 23"; the picture
is `i_hc170.tga`, the model's name between `i_` and `170`. What the other
roles are for is matched to the lexicon's wordings by their sense, and
how a ship with weapons shows them hasn't been seen: Reluva shows "Beam
Weapons" and "Torpedoes" with how many and their damage.

### The Structures tab

`hsolcur.wdf` (background `hs_cbkg.tga`): "CURRENT STRUCTURES" (2242), six
of the system's buildings in two columns of three, and back and next
(2198, 2199, at 90, 430 and 368, 430). Each building has its name (2104,
170x34), its picture's `_60.tga` (2103, 70, 92) and what it makes (2105,
70, 143), all in the turn's blue and in capitals; the right column's are
193 pixels right of the left's, and the rows 122 pixels apart. A box
beside the picture (2142) and one under the output (2106) are empty on
every screenshot.

- **Which and in what order:** the system's buildings in the save's
  order, down the left column and then the right: Sol's replicators,
  refinery and scanner, then its farms, databanks and reactors. Next
  moves on a column, as far as the last: the second screenshot shows the
  fourth to the eighth, farms, databanks and reactors, then universities
  and the shipyard. Xerxes' one building, its farms, is the top left.
- **The name:** "15 TYPE 2 MASS REPLICATORS", the count and plural, or
  the name alone for one ("SUBSPACE SCANNER"), on the box's lower line.
- **What it makes:** all of them, manned or not, with the planets'
  bonuses for food and energy (the Production tab's, without its 4%),
  and the output's wording from `edifbnft.bst`: Sol's 10 farms "+345
  FOOD", 300 with Earth's 15%; its 4 reactors "+260 ENERGY", 104 with
  150%; its 15 replicators "+225 INDUSTRY", its 10 universities "+170
  RESEARCH", "+1 DILITHIUM", "+2 SCAN RANGE". The shipyard's output is 0,
  and it shows the wording alone, its space kept: " BUILDS SHIPS".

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
player's empire's layout and its tabs' panels, `edifice.bst` and
`edifbnft.bst` (`Buildings`, `formats/buildings.cpp`), `planboni.bin`
(`PlanetBonuses`, `formats/planet_populations.cpp`), and `shiplist.sst`
and `shiptech.sst` (`ShipClasses`, `formats/ship_classes.cpp`), and draws
the frame, the title and turn, the system's figures, the build queue's
first item and the tab shown, which a click on its button chooses;
`systemProduction()` (`game/production.cpp`) works out the figures, and
`buildableStructures()` and `buildableShips()` (`game/build_list.cpp`)
the lists, from the save's technology (`readSavedTechnology()`). The engine opens it from the game menu's system
button (`GameState::systemToShow()`), draws the galaxy screen's strip
under it with that system selected, and goes back to the galaxy screen by
the menu's galaxy button; the main menu's Continue goes back to whichever
of the two was shown. A click on a list's row chooses it;
Build adds it to the build queue (`queueBuild()`, `game/build_queue.cpp`)
and a click on a queued item takes it off (`unqueueBuild()`), but an
upgrade can't be queued yet; the Production tab's arrows, Buy, Systems
and the Energy tab's buildings do nothing yet, and the credits after the
first turn are the save's figure, not the screen's ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).
The unit tests cover the tables, the production rules on Sol's first
turn and after a turn (`botf.unit.tables`: "buildings", "production"),
the lists' rules (`botf.unit.tables`: "build list"), the queue's
(`botf.unit.tables`: "build queue"), the sliders' cells, the energy's
slider, the Structures tab's columns and scrolling, the lists' pictures,
and Build and the queue's slots (`botf.unit.screens`: "system"); the
queue saved and read again (`botf.unit.saving`: "saved game written");
the engine test opens the screen and goes back.

Drawn so from both saves, every tab's screenshot above the strip is
matched but for the pointer and Xerxes' credits.

## Sources and checks

- **Where the facts come from:** `hsolars.wdf`, `hlabor.wdf`,
  `edifice.bst`, `edifbnft.bst`, `planboni.bin` and the pictures in the
  English `stbof.res`; the user's screenshots of the system screen's tabs,
  December 2026: Sol at the first turn of a new game (Federation), with its
  save, and Xerxes at the eleventh turn of the second game, with its save.
- **How it was checked:** drawn by Reluva from those saves and compared
  pixel by pixel with every tab's screenshot.

## Open questions

- How the lists scroll past ten rows, how an armed ship's weapons read,
  and what the other ship roles are for.
- Which buildings the Basic Shipyard's rule covers beyond it, and the
  system statuses besides the home system.
- Which buildings the Energy tab puts under Special, and how it shows
  more than one of a kind.
- Where the 4% on food, industry and energy comes from, and whether
  intelligence gets anything; whether a planet's bonus needs it to be
  lived on or terraformed.
- The credits after the first turn.
- Where the build mode (manual or automatic) is saved; how the game adds
  to the queue and takes off it, how it queues an upgrade, and how it
  shows an item of more than one; what systInfo's 0x84 counts, and
  whether it starts again when the first item changes.
- Which cells the labor pool lights for idle workers: the first or the
  last.

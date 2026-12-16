# Evil Under the Sun: the inventory and the notebook

> **Status:** partial · **Code:** `src/engines/awe/game/scene_windows.cpp` (`InventoryRules::windows`), `src/engines/awe/game/scene_interface.cpp` (shared), `src/engines/awe/euts/script.cpp` (`notevalid`) · **Checked against:** the code (`euts.exe` against `motoe.exe`); each window drawn and clicked with `awe page-shot` · **Confidence:** from the code unless marked

## Overview

Orient Express has one window with seven tabs and six pages
([../../motoe/systems/interface.md](../../motoe/systems/interface.md)).
Evil Under the Sun replaces it with four windows, each its own picture,
shown one at a time (`[0x499db0]`, built at `0x41afc0`):

| Window | Picture | Size | Place |
|---|---|---|---|
| Inventory | `windowinventory.png` | 510 × 608 | (257, 10) |
| Examine | `windowexamine.png` | 510 × 608 | (257, 10) |
| Notebook | `windownotebook.png` | 776 × 608 | (124, 10) |
| Instructions | `windowinstructions.png` | 510 × 608 | (257, 10) |

Each is centred across the screen, 10 pixels down. Below, places are
from the window's corner.

## How it works

### Opening and closing

The windows' manager toggles (`0x41b1a0`), switches (`0x41b210`) and
takes clicks (`0x41b490`).

- **Opening.** The drop-down's briefcase opens the inventory and its
  notebook opens the notebook. A right click and I open the inventory.
  With a window open, each of those closes it, whichever it is. With
  none open and an item in hand, they only put the item back.
- **Right click** (`0x4192a0`). It opens or closes the inventory from act
  2, or once `interface_inventory` is set. In act 1 before that, it only
  closes a window, once `interface_notebook` is set.
- **I** (`0x4196e1`). It doesn't test `interface_inventory`, so in act 1
  it opens the inventory before the briefcase is given.
- **Fading.** A window fades in and out at 1000 a second, as Orient
  Express's. Moving from one window to another is instant, with no
  crossfade.
- **Clicks.** A click on the window's picture is the window's.
  - A click off it closes the notebook, and also the inventory and
    examine with nothing in hand.
  - With an item in hand, a click off the window uses the item on the
    scene. If that click lands while examine is open, the window goes
    back to the inventory (`0x41b63b`).
  - The instructions take every click: X closes, anything else goes back
    to the window before.
- **Conversations** close the window as Orient Express's do.

### The inventory

Built at `0x41c830`.

- **Grid.** 4 × 4 boxes, 96 pixels square, 112 apart, from (40, 56).
  Each item's `inv` picture sits in its box's corner, where Orient
  Express's sat 5 pixels in.
- **Blinking.** An item just taken blinks for 5 seconds of the window
  open, as before.
- **Description.** The item under the mouse's description is shown in
  (45, 515) to (465, 563), font 6, colour 6, centred.
- **Buttons.**
  - "?" at (8, 15) to (27, 35) shows the instructions.
  - X at (480, 15) to (500, 35) closes the window.
  - The line along the top pages through the boxes. The blip is placed
    59 + page × 374 / (pages − 1) across, 33 down. The arrows' hit areas
    reach to the blip (`0x41d006`), and a dragged blip goes to the nearest
    page when let go.
- **Picking up.** A click on an item picks it up.
- **Putting down.** A click on an empty box puts the held item there.
  Putting it back in its own box within a third of a second
  (`[0x48390c]`) is a double click: examine.
- **Combining** (`0x41e6a0`). A click with the held item on another item
  combines them. Orient Express swapped them, and had a page for
  combining.
  - The row used is the first in `combinelist.txt` whose Parts are each
    one of the two, whose Can Combine is set and whose Condition holds.
  - The other item is used up. The held one is too, unless the Results
    name it.
  - The Results are put in the bag, not blinking, the first in the other
    item's box.
  - Then the row's Event runs, else `talk gen_combine`. With no row,
    `talk gen_nocombine` runs and the item stays in hand.
  - There's no taking apart: Can Decombine is read and not used.
- **The cursor** turns to the cog over an item the held one combines
  with (`0x41b600`). The held item's picture sits 31 pixels in from the
  cursor, where Orient Express's sat 26 in.

### Examine

Built at `0x41b7b0`.

- **The item.** The item in hand, which goes back in the bag; else the one
  examined before, if it's still there; else the first.
- **Picture.** Its `exa` picture, else its `inv`, centred in (40, 56) to
  (472, 376).
- **Text.** The Examine Description in the bar. The back's text
  (`itemlist.txt`'s seventh column) is used on the back, if set.
- **The columns.** `itemlist.txt` has the Examine Description in its
  fourth column and the Examine Event in its sixth (`0x4218a0`). That is
  Orient Express's order swapped.
- **Buttons.**
  - "?" and X, as the inventory's.
  - The line steps through the items in the bag, with its arrows not
    widened.
  - The arrow at (152, 391) to (247, 487) goes back to the inventory.
- **The magnifier** at (265, 391) to (358, 487).
  - It turns the item over (`select1`, `discovery`) and runs the Examine
    Event.
  - It works only on the front, and only when the item has an `ex2`
    picture or its Examine Event's leading `(condition)` holds
    (`0x41c5b0`; an event with none holds).
  - Otherwise `maggrey.jpg` greys it at (266, 394).
- **Full screen.** A back larger than 450 × 350 is shown full screen
  over the scene darkened to 192 (`0x41bf3c`). Any click turns the item
  back to its front. Seven of the eight `ex2` pictures are that large.

### The notebook

Built at `0x41ee10`. A two-page spread. There is no X, no "?" and no line.

- **The left page.** `scrapbook\contents.txt`'s rows whose Condition
  holds, from (62, 46), each 5 pixels below the one before. They are in
  font 4, the open section's in font 5, colour 13. A click on a row's
  text opens its section (`select1`).
  - The sections are known by their rows (`0x41f8f2`): instructions,
    suspects, timetable, maps, documents and stopwatch timings.
  - The timetable and maps rows have the Condition `null`, so they are
    never shown. They are Orient Express's tables, left over.
- **The right page** runs from (415, 46) to x 720. A line that would
  reach y 555 starts the next page. The arrows are
  `scraparrowbackward.png` at (412, 555) and `scraparrowforward.png` at
  (685, 555), and play `mouseover1`.
- **Instructions** (`0x421080`). Each shown entry, wrapped, struck
  through once its Checkmark Condition holds.
- **Suspects** (`0x420540`, `0x420df0`). The names, each once.
  - A click shows that suspect: the labels, then the facts from past the
    widest label. It is one page however long, and the back arrow
    returns to the list.
  - Over a name, the first of 21 portraits whose name is in it is drawn
    at the mouse: `locations\poirot.flat\cutouts\cursor_<name>.tga`
    (`0x41f330`).
- **Documents** (`0x4209f0`). The names.
  - A click shows `inventory\scrapbook\<Entry>` full screen over the
    scene darkened, and runs the row's Event.
  - Any click puts the document away.
- **Stopwatch timings** (`0x421250`). `<route> - <minutes>` once the
  second Condition holds (timed twice), else `<route> - TBD`. The routes
  are 10 pixels apart.
- **Unread** (`0x420720`). An unread suspect or document is drawn in
  colour 14 while the caret blinks off. That makes it blink.
  - A suspect is unread while `read_<name>` is less than the facts shown
    about them. Reading sets it to that count.
  - A document is unread until `read_<picture>` is set.
- **`notevalid`** (`0x41ff30`) holds while an instruction is shown and
  not ticked. Asking turns the notebook to the instructions.
  `gen_poirot.txt`'s hints 10 to 12 use it.

## In Reluva

- `InventoryRules::windows` gives a game these windows in place of
  Orient Express's. `InventoryRules::itemColumns` gives `itemlist.txt`'s
  columns. Both are set for `euts`.
- The windows work as above, drag included.
- The timetable and the maps are drawn, as plainly as the code reads,
  though the game never shows them.
- The instructions window draws nothing but its picture, whose text is
  part of it.
- For `awe game-run`'s route search, a document with an Event is a
  `read` action (`read|<scene>|||<choices>|<name>`): the Event run as the
  click on its name runs it, the document not shown. Act 1A needs one,
  the Parsons story's `tag exafileparsons`.
- The player's hand (`awe game-run -hand`, `ScenePage::handStepWindows`)
  works these windows with the mouse and keys alone. I opens and closes
  the inventory and puts an item in hand back. An item is taken up from
  its box, turning the line's pages to it, and used with the window
  shut. A combine clicks the first part on the second. An item is turned
  over by a double click on its box, then the magnifier. A document is
  read from the drop-down's notebook, its contents row, then its name.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above.
- **Data:** the install's `text\scrapbook\*.txt`, `itemlist.txt` and
  `combinelist.txt`.
- **Pictures:** drawn with `awe page-shot` in Poirot's flat, act 5:
  - the inventory, with an item's description;
  - examine, reached by a double click;
  - combining the brush and the mineral oil, with the cog over the oil;
  - the notebook's contents, the suspects' list blinking and a portrait;
  - Major Barry's page and the J.N. letter full screen.
- **Test:** `awe.unit.euts` "notevalid".
- **A click that closes a window** is the window's alone: the mouse-down
  handler asks the window first (`0x418f5c`) and, if it took the click,
  leaves (`0x41919e`); a click off the window closes it (`0x41b54d`), as
  does its X (`0x41cfad`). Only with an item in hand and the inventory or
  examine open does a click off the window reach the scene, as the item
  used there.

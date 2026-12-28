# The Mystery of the Mummy: the inventory and the panels

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/inventory.cpp`, `src/engines/phoenixvr/game/panels.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; level 1's inventory opened, closed, in Reluva · **Confidence:** confirmed unless marked

## Overview

What Holmes picks up goes into the *inventory*: a grid of cells, five
across, of which three rows are shown at a time, on a screen of its own,
the still `inventory.vr` each level has. An item is a variable of the
script and a sprite, both by its name; what happens to it the scripts
see as the value its variable is given. One item at a time can be *in
the hand*: carried by the pointer, for a hot spot's click to test.

Over the warps the game puts a *panel* of its own: the frame round the
screen's corner with the inventory's and the notebook's buttons, or the
inventory, or a menu ([menus.md](menus.md)). `Display` shows and hides them.

## How it works

### An item

An item (0x88 bytes, vtable 0x4760d8) has its name, which is its
variable's and its sprite's; its number, the line of `data\EN\items.txt`
that names it to the player (from 1; [text.md](../formats/text.md));
its cell in the grid; its uses left; and its state (+0xc), as bits:

| Bit | Means |
|---|---|
| 1 | had |
| 2 | in the hand: 3 |
| 4 | used up: 5 |
| 8 | never shown: 9 |

The inventory (0x41e2d0, made at start-up with the list's name, the
place 320, 240, five across, three down and cells of 50 x 50) keeps two
lists: the items shown, each in a cell (+0x17c), and the others, never
shown or used up (+0x18c). A new item is given the first free cell, row
by row (0x41ee88), and takes it only if shown; one never shown, or used
up, keeps the cell's place as its own, which a save keeps; the grid grows by rows as it needs to, with no end
(0x420ba0). The item in the hand is a global (0x48e89c). Items are
found by name, upper and lower case apart (0x420c90, 0x420d30).

The scripts' values for an item's variable are 0 before it's had, 1 had,
2 in the hand, 3 gone (used up or taken away).

### The commands

| Command | What it does | Value |
|---|---|---|
| `Add_Item(name, n[, sound])` (0x411930, 0x41ee40) | Nothing if it's had already, in either list. Else had, in the first free cell; with a third word not 0, `noise1.wav` of the level is played. | 1 |
| `Add_Invisible_Item(name, n)` (0x411c70) | As `Add_Item`, `n` not read (1): state 9, never shown. | 1 |
| `Remove_Item(name)` (0x420820) | Taken out of either list, from the hand too. Nothing if it isn't had. | 3 |
| `Take_Item(name)` (0x420dd0) | An item shown and in state 1 put in the hand; its sprite carried, 50 right of the pointer and 50 down (0x422180). One already in the hand stays in state 3. | 2 |
| `Use_Item(name[, consume])` (0x411ea0, 0x421040) | Only for the item in the hand, if it's that one. With `consume` (1 when not given), a use counted; none left, it's used up, out of the grid. The hand is emptied. | 3 used up, else 1 |
| `Drop_Item()` (0x4212d0) | The item in the hand back in its cell; the words aren't read (the scripts write `drop_item(I_YELLOW_STICK)`). | 1 |
| `Resurrect_Item(name...)` (0x420a30) | An item not shown, back in the grid's first free cell, had. No script uses it. | 1 |
| `Name_Item(old, new)` (0x421370) | The item in the hand renamed: its variable and sprite too. No script uses it. | — |
| `Cursor_Item(name, s, n)` (0x411de0, 0x421700) | The pointer by the item's state ([pointers.md](pointers.md)). | — |
| `Animate_Items(item, animation...[, used])` (0x411f70, 0x421ed0) | Each animation played (`Play_Animbloc`, value 1, 25 a second) if its item is had, in either list; with a last `used` not 0, only if it's used up (state 5). | — |
| `Lock()`, `Unlock()` (0x412240, 0x412280) | While locked, clicks on the inventory do nothing and no panel can be shown (taking one away still can, 0x40c487). Level 3 locks while a large thing hangs on the pointer. | — |

Most items are used once. `WINE_BOTTLWISK` and `WINE_BATON` twice, and
`W_MATCHES` three times (0x41efe7, 0x41f0dc). Some items are objects of
their own, with a callback for putting another to them in the inventory
(0x423260): `I_BAG`, `WINE_STICK`, `WINE_STICK2`, `ST_LAMP`, `I_AXE`,
`I_LAMP`, `I_LAMP1`; `I_PACKAGE` holds `I_RIBBON` and the four mosaics
(0x424c10) ([items.md](items.md)). Only `I_BANDAGE`, `I_RIBBON` and `I_CORR_CLOTH` are kept
from one level to the next (+0x8, 0x41eb40 at the level's end,
0x40b778; [saves.md](saves.md#a-levels-end)).

### The panels

The panels are a list of eleven (engine +0x1d0); the one shown is
0x47ce18, -1 at first; the box that asks shown over it is 0x47ce1c, of
the three (engine +0x1e0, 0x40c750), or -1. Of them:

| Panel | What it is |
|---|---|
| 0 | the main menu (0x42a780) |
| 1 | the inventory's button alone (0x427f70) |
| 2 | the frame, `inter.tga` (640 x 480, by its middle at 320, 240), with the inventory's and the notebook's buttons (0x4278f0, 0x427e60) |
| 3 | `General_Menu.vr` (0x4283c0) |
| 4 | `Options_Menu.vr` (0x429550) |
| 5, 6 | `Load_Menu.vr`: loading and saving (0x432ea0, 0x432300; [saves.md](saves.md)) |
| 7 | the inventory (0x41e2d0) |
| 8 | `letter_inventory.vr` (0x42a5f0) |
| 9 | `Notes_Menu.vr` (0x42bd90) |
| 10 | a plain one (0x427720) |

A button (0x403fb0) is `data\<name>.tga`, `<name>_down` while pressed,
placed by its middle; its box is the middle and a half width and height
each way (0x404673). The inventory's button, `inventory`, is at (65, 425),
31 and 34 each way; the notebook's, `notebook`, at (155, 429), 22 and 24.
The inventory's arrows, `arrow2` up and `arrow` down, are at (90, 80) and
(90, 340), 12 and 20 (0x41e44f, 0x41e47f).

`Display(on[, panel[, 0, button, x, y]])` (0x412080) does nothing while
no panel is shown. `panel` is the one given if not 0, else the one
shown. Showing one (0x40c430) that isn't shown already takes the screen
sprites 0 to 100 away, hides the one shown, keeps it to go back to
(+0x3a8), and shows the new one; taking it away shows the one before.
With all six words and the third 0, it moves the panel's button
`button` to (x, y), by its middle: the close-ups put panel 1's button
out of sight with `Display(1, 1, 0, 0, -100, 0)`. Panel 2 is shown at
each level's load (0x40b5ea).

### The inventory's screen

Showing panel 7 sends the game to `inventory.vr` (event 3, 0x4277b0);
taking it away sends it back (event 5). The loop handles 3 as
`Sh_Goto_Warp`'s, by `Goto_Warp`'s worker (0x40d344, 0x438af0), and 5 by
`Go_Back`'s (0x40d446, 0x438e00). Beside the engine's own way back, the
game keeps the warp's name (0x48c04c) and a list of those before it
(+0x3e8): 3 puts the name it leaves on the list, 5 takes the last one
back. The frame's notebook button keeps that name for the save
(0x427d00, to +0x3f8) before it shows the menu, whose own warp would
change it. The levels' `inventory.tst` has one hot spot, the round
button at the bottom right, whose `[test]:0` is `Display(0)`.

Each item shown in the three rows is drawn (0x421ca0) as a screen sprite
by its name, its hot point at the middle of its cell (the cells' edges
are a table, 0x47e348, drawn by hand on the picture); the cell of the item
in the hand is drawn empty. The name of the item in the hand, its line of
`items.txt`, is written in white in the game's font from (180, 400), in
a box 400 x 60.

The pointer over the screen (0x421920): 1 of the idle ones over an item
or with one in the hand, else 0. A click is the button let go: the
panels' mouse is the buttons held, either, from the window's messages
(0x437dc0), and each frame let go is held at the frame before and not
now (0x40b240, read only at 0x421a2e). The press goes on to the hot
spots, as any not over a button does:

- **Nothing in the hand**, on an item's cell: it's taken, as `Take_Item`.
- **An item in the hand**, on its own cell or an empty one: it's put
  there (value 1). On another item's cell, nothing.
- **Before either**, an item had with a callback runs it, the item in the
  hand or none given to it ([items.md](items.md#when-a-callback-runs)).
- The arrows move the rows shown by one, while there are rows that way.

## In Reluva

`src/engines/phoenixvr/game/inventory.cpp`: `Inventory` holds the two
lists and the hand, and gives each command and each click as the value
to give the item's variable. `src/engines/phoenixvr/game/panels.cpp`:
`Panels` holds the panels with their buttons, the one shown and
those before, and draws them, the inventory's items too.
`src/engines/phoenixvr/game/game.cpp` gives the commands; it takes a
click for a panel's button or the inventory's cells before the hot
spots. A new game's inventory starts empty; a level's end keeps only the
bandage, the ribbon and the cloth (0x41eb40), and lets every item not
shown go (0x41ecf2), so level 1's used-up `I_WOOD` can be had again in
level 4. Panel 10, the plain one, is shown empty (0x427720). A saved
game keeps the items ([save.md](../formats/save.md)). Showing a panel
or taking it away empties the screen's sprites ([sprites.md](sprites.md)).
A cell takes its click as the button is let go, as the game's does.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-inventory-and-the-panels));
  the levels' scripts and `inventory.tst`; the panels' pictures.
- **How it was checked:** in Reluva, level 1's hall: the frame and its
  buttons drawn; a click on the bag opening the inventory, its cells and
  arrows where the picture has them; a click on the round button closing
  it, back to the hall. `game.exe` run in Reluva's x86 emulator
  ([research/running.md](../research/running.md)): the hammer in the
  hand in level 3, drawn by its middle as Reluva draws it (0x44c230),
  in the same place against the hand pointer in each. The unit tests (`phoenixvr.unit.inventory`,
  `phoenixvr.unit.game`): each command's value, the uses, the cells
  taken and freed, the scroll, the clicks, a lock; `Display` going to the
  inventory and back.

## Open questions

None.

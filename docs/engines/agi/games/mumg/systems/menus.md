# Mixed-Up Mother Goose: the menus

> **Status:** done · **Code:** `src/engines/agi/game/menus.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

*Esc* opens a row of menus at the top of the screen. The game waits
meanwhile.

## How it works

### Making them

Logic 101 makes them as the game starts: `set.menu` adds a menu,
`set.menu.item` an item to the last one, with the controller it stands for,
and `submit.menu` ends it. A menu without items is left out *(from the
code)*. This game's:

| Menu | Items |
|---|---|
| Info | Help, About MG |
| Game | Put away my game, Begin where I left off, Begin a brand new game, Quit this game |
| Special | Sound ON/OFF, Joystick; between them, on a PC with neither an EGA nor a Hercules display, RGB monitor *(from the code)* |
| Speed | Fastest, Fast, Normal, Slow |

### Where they are

- **The titles** are in row 0, black on white, the first at column 1 and
  each a column after the one before it. The open one is white on black.
- **The items** are from row 2 down, in a white box with a black line around
  it. They start at the title's column, or as far left of it as the first
  item needs to end at column 39 (`0x9152`).
- **The chosen item** is white on black. One that `disable.item` turned off
  has only every other pixel of its letters (`0x2c44`) *(from the code)*.

### Choosing

`menu.input` asks for the menus, if flag 14 is set. They open in the next
cycle, before anything else is taken from the player (`0x92f6`), with the
menu and the item that were last chosen.

| Key | What it does |
|---|---|
| Up, down | The item before or after, going round |
| *Page Up*, *Page Down* | The first or last item *(from the code)* |
| Left, right | The menu before or after, going round |
| *Home*, *End* | The first or last menu *(from the code)* |
| *Enter* | Chooses the item, and closes. It does nothing on one turned off |
| *Esc* | Closes |

The item's controller goes in the queue, as if its key had been pressed
([input.md](input.md#the-queue)). The status line is written again as they
close, or its row made black if it's off.

## In Reluva

`Menus` keeps them, and `choose` opens them until the player is done. The
box is as wide as the first item, as in the original, so a game with longer
ones after it must fill the first with spaces, as this one does.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given; logic 101
  for the menus themselves.
- **How it was checked:** opened, gone through and chosen from with the same
  keys as in a recording of the original
  ([TESTING.md](../TESTING.md#against-the-original)): the titles, boxes and
  chosen items were the same.
- `agi.unit.menus` and `agi.unit.screen`.

## Open questions

- None known.

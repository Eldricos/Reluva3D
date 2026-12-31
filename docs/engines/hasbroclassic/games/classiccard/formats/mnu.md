# Parker Brothers Classic Card Games: the menus (`.mnu`, `.inc`)

> **Status:** partial · **Code:** none yet · **Checked on:** the English CD's `ClassicCard.mnu` and 28 `.inc` files, every menu and part (December 2026) · **Confidence:** the text's layout confirmed; what the fields mean inferred unless marked

## Overview

Every screen of the game, the games' tables included, is a *menu* of
numbered *parts* (its *submenus*: buttons, texts, places for cards),
described in plain text. `Menu/ClassicCard.mnu` is where the program
starts, and names the rest. The board games have a `ClassicBoard.mnu` of
their own ([the program](../research/program.md#one-of-two-games)).

## Layout

Lines of text, ended as in Windows. A line that starts with `#` is a
comment; blank lines and what's before a field's name are skipped.

### `ClassicCard.mnu`

In order:

1. **Thirteen lines naming [picture](obj.md) files:** `cursors.obj`,
   `classic.obj`, `login.obj`, `nameplate.obj`, and `back.obj` nine
   times, which seems to stand for a place filled later.
2. **Three settings:** the background's colour (0), the hypertext's
   colour (5) and the font (1).
3. **Seven fonts**, by name: `Comic08`, `Comic10`, `Comic12`, `Comic14`,
   `Shadow08`, `Shadow10`, `Comic06`.
4. **The menus' files:** a line of `$` and a name takes in that `.inc`
   file: 28 of them.
5. **`~`**, the end, as every `.inc` file ends too.

### A menu

93 in all. Each is these fields in this order, a line each as
`NAME : value`, then its parts, then a line of `*`:

| Field | Values |
|---|---|
| `MENUID` | Its number, and a second one: `200,2` |
| `MENUTYPE` | 1 for 65 of them, 300 for 27 (the dialogs), 0 for one |
| `MOVEABLE` | 0 |
| `ACTIVE` | 0, or 1 for two of them |
| `SPRITEID` | Its picture's number; -1 for none |
| `ACCELERATOR` | 0 |
| `DRAW TYPE` | 0, but for one |
| `SHARE` | 0 or -1 |
| `X-CORD`, `Y-CORD` | -1: where the picture says |
| `DESC` | A text; blank but for one |

### A part

918 in all, of three kinds, told by their fields:

| Fields | How many |
|---|---|
| `SUBMENUID`, `SUBMENUTYPE`, `FONTTYPE`, `ACTIVE`, `SPRITEID`, `ACCELERATOR`, `DRAW TYPE`, `SHARE`, `SOUNDTYPE`, `DESC` | 874 |
| An animation: `SUBMENUID`, `SUBMENUTYPE`, `SPEED`, `ACTIVE,ANIM ACTIVE`, `SPRITEID`, `ACCELERATOR`, `NUMBER FRAMES`, `SHARE`, `SOUNDTYPE`, `DESC` | 32 |
| Another animation: as the first kind, with `ACTIVE,Animation active,loops,direction` for `ACTIVE` and `Number Frames` for `DRAW TYPE` | 12 |

`SUBMENUTYPE` has 37 values; 300, 30, 60, 50, 3 and 61 are the most
used, and the buttons are 50. `SPRITEID` may be several pictures, as
`5,8`: a button's, up and down. `DESC` is the part's text, `OK`.

## In Reluva

Nothing reads them yet ([PLAN.md](../PLAN.md#phases), phase 5).

## Sources and checks

- **Where the facts come from:** the files, their comments and field
  names among them. The program's reader hasn't been traced.
- **How it was checked:** a script took every menu and part apart by the
  fields above, with none left over.

## Open questions

- What each `MENUTYPE`, `SUBMENUTYPE` and `DRAW TYPE` does, and `SHARE`.

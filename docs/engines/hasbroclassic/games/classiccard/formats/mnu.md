# Parker Brothers Classic Card Games: the menus (`.mnu`, `.inc`)

> **Status:** partial · **Code:** `src/engines/hasbroclassic/formats/menus.cpp` · **Checked on:** the English CD's `ClassicCard.mnu` and 28 `.inc` files, every menu and part (December 2026) · **Confidence:** the text's layout confirmed; what the fields mean from the code unless marked

## Overview

Every screen of the game, the games' tables included, is a *menu* of
numbered *parts* (its *submenus*: buttons, texts, places for cards),
described in plain text. `Menu/ClassicCard.mnu` is where the program
starts, and names the rest. The board games have a `ClassicBoard.mnu` of
their own ([the program](../research/program.md#one-of-two-games)).

## Layout

Lines of text, ended as in Windows. A line that starts with `#` or `;` is
a comment, and blank lines are skipped. A field's value is what follows
its first `:`. The program goes by the fields' order alone: their names
are labels that it never looks at.

### `ClassicCard.mnu`

In order:

1. **Thirteen lines naming [picture](obj.md) files:** `cursors.obj`,
   `classic.obj`, `login.obj`, `nameplate.obj`, and `back.obj` nine
   times, for an area filled later. A line's place, from 0, is its area's
   number (`0x4a51f5`).
2. **Three settings:** the background's colour (0), the hypertext's
   colour (5) and the font (1).
3. **Seven fonts**, by name: `Comic08`, `Comic10`, `Comic12`, `Comic14`,
   `Shadow08`, `Shadow10`, `Comic06`. A part's font is its place among
   these, from 1 ([fnt.md](fnt.md)).
4. **The menus' files:** a line of `$` and a name takes in that `.inc`
   file: 28 of them.
5. **`~`**, the end, as every `.inc` file ends too.

### A menu

93 in all, read at `0x4a3d65`; the program has room for 160, with 120
parts each. Each is these fields in this order, a line each as
`NAME : value`, then its parts, then a line of `*`:

| Field | Values |
|---|---|
| `MENUID` | Its number, and the area its pictures are in: `200,2` |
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

918 in all, each the same ten lines. A line may hold several numbers,
with commas between them:

| Field | Numbers | What |
|---|---|---|
| `SUBMENUID` | up to 4 | Its number in the menu |
| `SUBMENUTYPE` | up to 4 | What it is: 37 values, of which 300, 30, 60, 50, 3 and 61 are the most used; 50 is a button *(inferred)* |
| `FONTTYPE` or `SPEED` | up to 6 | Its text's font, or an animation's speed |
| `ACTIVE` | up to 4 | Whether it's there to begin with; an animation's have more |
| `SPRITEID` | up to 7 | Its picture, then its others, as `5,8`: a button's, up and down; -1 for none |
| `ACCELERATOR` | up to 2 | |
| `DRAW TYPE` or `NUMBER FRAMES` | up to 6 | How it's drawn, or how many pictures an animation has |
| `SHARE` | up to 2 | For a part with no picture of its own, the picture whose place it takes *(inferred)* |
| `SOUNDTYPE` | 1 | |
| `DESC` | | Its text: `OK` |

Types 31, 35, 220 to 228 and 240 to 261 are animations, which the program
puts on a list of their own (`0x4a4fce`).

## Behaviour

### Which pictures a menu uses

The program loads files into the areas as it goes (`0x56157e`), so the
script alone doesn't say which file a menu's pictures are in:

| Area | File | Where it's loaded |
|---|---|---|
| 1, 3, 4, 7 | `cursors.obj`, `classic.obj`, `login.obj`, `nameplate.obj` | The script |
| 2 | `selectcard.obj` | `0x563e66` |
| 6 | `variations.obj` | `0x565993` |
| 8 | The screen's own: a game's (`Rummy.obj`), `startgame.obj`, `Opponent_Selection.obj`, `netsetup.obj` | `0x5615d1`, `0x564b75`, `0x562a98`, `0x566818` |
| 9, 10 | A game's cards and its animations | `0x5615d1` |
| 11 | `back.obj`, `highscore.obj` | `0x55ef52`, `0x55f485` |
| 12 | `credits.obj`, `options.obj` | `0x55e0e4`, `0x55e1ab` |

The dialogs are in area 8, and each game's file has their pictures by the
same numbers.

## In Reluva

`readMenuScript` reads the script and its files into `Menu` and `MenuPart`,
with the fields whose meaning is known, and `menuPictureFile` has the
table above.

- The data viewer's Menus page draws each with its pictures and texts,
  and says what's written of each part. It draws a menu as it begins: what
  the program changes later (a face chosen, a grey button) isn't there.
- `reluva-tool hasbroclassic menus` lists them all.

## Sources and checks

- **Where the facts come from:** the files, their comments and field
  names among them, and the program's reader (`0x4a3d65`, `0x4a51f5`).
- **How it was checked:** the game-files test's `data` step reads every
  menu and part, with nothing left over. The sign-in screen, the choice of
  game and the choice of how to play, drawn from their scripts' pictures,
  were the same as the running program's screen in 96, 97 and 89 of every
  100 pixels; the rest is what the program had changed or written there.
  `hasbroclassic.unit.menus` reads made-up scripts, good and bad.

## Open questions

- What each `MENUTYPE`, `SUBMENUTYPE` and `DRAW TYPE` does.
- What the numbers after a field's first are for, but for `SPRITEID`'s.
- How `SOUNDTYPE` counts.

# The Mystery of the Mummy: scripts (`script.lst`)

> **Status:** decoded · **Code:** `src/engines/phoenixvr/formats/script.cpp` · **Checked on:** the English release's scripts, every one read to its end · **Confidence:** confirmed unless marked

## Overview

The game is written in plain-text scripts, one per level
(`level1\script.lst` to `level5\script.lst`) and one at the top of the
game's folder (`Script.lst`), which plays the logos and opens the main
menu. A script declares its variables, then each place the player can
stand (a *warp*: a picture and its hot spots) with what each hot spot
does. Level 1's header calls it "for Phoenix 1.7 Created 09-04-02 by
Andriy U".

## Layout

Lines end in CR LF. Keywords and names are in any case (`[IFAND]`,
`[ifand]`; `Display_Message`, `display_message`), and file names are in
another case than the disc's as often as not. Lines are indented with
tabs and spaces, which mean nothing.

### Comments

A line's text from a `;` or a `//` on is a comment. Most comments start a
line (`;****`, `//sh_goto_warp (...)`), but some follow a command
(`End_Script();****`, `Set_View_Clip(360,80) // ...`).

### Marks

A mark is a word in brackets at the start of a line, most followed by `:`
and a value.

| Mark | Value | What it starts |
|---|---|---|
| `[var]` | `name` or `name = value` | A variable, with its value at the start (a whole number, or one with a fraction, `0.5`) or none |
| `[warp]` | `picture.vr, hotspots.tst` | A place: its picture ([vr.md](vr.md)) and its hot spots ([tst.md](tst.md)); the menus' warps name a `.tst` that isn't there |
| `[test]` | a number | The script of hot spot *n* (from 0, in the `.tst`'s order), what a click on it does; test -1 is run on entering the warp |
| `[stest]` | a number | A script no click starts, run by number from other scripts *(inferred)* |
| `[clic]` | (`:` and nothing, or nothing) | The test's lines a click runs; before any of `[clic]`, `[in]`, `[out]`, a test's lines are its click's |
| `[in]`, `[out]` | none | The test's lines run when the pointer comes over the hot spot, and leaves it |
| `[ifand]` | conditions, `,` between | The lines up to `[else]` or `[endif]` run if every condition holds |
| `[ifor]` | conditions | The same, if any holds |
| `[else]` | none | The lines up to `[endif]` run if the conditions didn't hold |
| `[endif]` | none | The end of an `[ifand]` or `[ifor]`; they nest |

A condition is `left op right`, `op` one of `=`, `!=`, `<` and `>`, each
side a variable or a number. `1=0` is used to switch a condition off.

### Lines

Between marks, each line is one of:

- **a command:** a name, then its arguments in parentheses, `,` between
  them, spaces around them meaning nothing: `sh_goto_warp (warpab.vr)`,
  `Play_Animbloc(enigma,RESULT,1,30)`. Arguments are numbers, variables,
  file names, and constants with a leading `_` (`_ON_TEST`,
  `_CURSOR_BOUND`);
- **an assignment:** `name = value`, the value a number or a variable.

### The commands

The commands the scripts use, by how often (in levels 1 and 2 and the
top script). What each does is to be worked out as the interpreter is written; until
then the names and arguments are all there is.

| Command | Uses | Arguments as written |
|---|---|---|
| `sh_cursor_set` | 302 | a constant (`_ON_TEST`, `_ON_IDDLE`), a pointer's number |
| `play_animbloc` | 239 | an animation of the warp's picture, a variable, two numbers (`1,30`) |
| `sh_goto_warp` | 223 | a picture: the warp to go to |
| `event` | 128 | a number, sometimes a constant (`_OUT_EVENT`) |
| `sh_play_sound` | 118 | a `.wav` |
| `display_message` | 113 | a message's number, a number (seconds? *(guessed)*) |
| `add`, `sub` | 80, 64 | a variable, then the two operands |
| `add_item`, `use_item`, `remove_item`, `drop_item` | 80, 34, 15, 2 | an item's variable, sometimes a number |
| `sprite_warp`, `sprite_load`, `sprite_loadv`, `sprite_screen`, `sprite_screenv` | 75, 70, 5, 8, 4 | a variable, a `.tga`, positions |
| `set_view_clip` | 68 | two angles in degrees (`360,80`) |
| `display` | 53 | numbers |
| `call` | 21 | a number |
| `sh_play_music`, `sh_stop_music` | 15, 13 | a `.wav`, a variable (the volume), a number |
| `sh_play_movie` | 13 | a `.4xm` |
| `load_cursors`, `load_letters`, `save_context`, `load_context`, `cursor_mode`, `set_jump_key`, `end`, `end_script`, `exit_game` | 1-3 each | |

## In Reluva

`src/engines/phoenixvr/formats/script.cpp` reads a script into its
variables, warps, tests and their lines, the conditions nested
(`parseScript`), and fails, naming the line, on anything else. Nothing
runs them yet. `reluva-tool phoenixvr script <script.lst>` prints a
script as it was read, and `reluva-tool phoenixvr script-check <game
folder>` reads every script, looks for each warp's files and counts the
commands.

## Sources and checks

- **Where the facts come from:** the scripts themselves, read as text.
- **How it was checked:** `reluva-tool phoenixvr script-check` reads
  every script of the English release without an error; the unit tests
  (`phoenixvr.unit.script`) cover each mark, both comments and the errors.

## Open questions

- What `[stest]` is for, and how it's started (`Event` or `Call`, by its
  number?).
- What the menus' warps do for hot spots, having no `.tst`.

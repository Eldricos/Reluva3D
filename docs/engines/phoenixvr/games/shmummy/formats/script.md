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
| `[warp]` | `picture.vr, hotspots.tst` | A place: its picture ([vr.md](vr.md)) and its hot spots ([tst.md](tst.md)); the menus' warps name a `.tst` that isn't there, so have no hot spots ([tst.md](tst.md#layout)) |
| `[test]` | a number | The script of hot spot *n* (from 0, in the `.tst`'s order); test -1 is run on entering the warp. Its lines before any of `[clic]`, `[in]` and `[out]` are what a click does if it has none of them, or what entering does for test -1 without an `[in]` ([interpreter.md](../systems/interpreter.md#when-a-test-runs)) |
| `[stest]` | a number | The script of the sprite in warp slot *n*: its `[in]`, `[out]` and `[clic]` run as the pointer comes over it, leaves and clicks it ([sprites.md](../systems/sprites.md#its-script-stest)) |
| `[clic]` | (`:` and nothing, or nothing) | The test's lines a click runs |
| `[in]`, `[out]` | none | The test's lines run when the pointer comes over the hot spot, and leaves it |
| `[ifand]` | conditions, `,` between | The lines up to `[else]` or `[endif]` run if every condition holds |
| `[ifor]` | conditions | The same, if any holds |
| `[else]` | none | The lines up to `[endif]` run if the conditions didn't hold |
| `[endif]` | none | The end of an `[ifand]` or `[ifor]`; they nest |

A condition is `left op right`, `op` one of `=`, `!=`, `<`, `>`, `<=`
and `>=` (level 3's dials use the last two), each side a variable, a
constant or a number; or a value alone, which holds if it isn't 0. `1=0`
is used to switch a condition off.

### Lines

Between marks, each line is one of:

- **a command:** a name, then its arguments in parentheses, `,` between
  them, spaces around them meaning nothing: `sh_goto_warp (warpab.vr)`,
  `Play_Animbloc(enigma,RESULT,1,30)`. Arguments are numbers, variables,
  file names, and constants with a leading `_` (`_ON_TEST`,
  `_CURSOR_BOUND`);
- **an assignment:** `name = value`, the value a number or a variable.

No script of the release has a line in no test or an `[ifand]` left
open. Run under emulation with `logos.lst` changed to have them, the
game says nothing of either and reads on:

- a line before the first warp, or after a warp and before its first
  test, is passed over;
- an `[ifand]` still open at the end of its test is left out, with every
  line after it in that test; the lines before it run, and the other
  tests are as written. Only a single `[ifand]` left open was tried.

### The commands

The commands the scripts use, by how often (in all six scripts). What
the ones Reluva runs do is in [interpreter.md](../systems/interpreter.md)
and the pages it links; for the others the names and arguments are all
there is so far.

| Command | Uses | Arguments as written |
|---|---|---|
| `sh_cursor_set` | 1,012 | a constant (`_ON_TEST`, `_ON_IDDLE`), a pointer's number |
| `sh_goto_warp` | 601 | a picture: the warp to go to |
| `play_animbloc` | 553 | an animation of the warp's picture, a variable, the value it's set to when it ends, frames a second (`1,30`) |
| `sh_play_sound` | 329 | a `.wav`, sometimes a volume not used and `0` to play it over and over ([sound.md](../systems/sound.md)) |
| `display_message` | 300 | a message's number, the seconds it's shown ([messages.md](../systems/messages.md)) |
| `sprite_warp`, `sprite_load`, `sprite_loadv`, `sprite_screen`, `sprite_screenv` | 323, 289, 5, 11, 4 | a slot, a sprite's name, its place, its frames ([sprites.md](../systems/sprites.md)) |
| `event` | 214 | a test's number, sometimes which part (`_OUT_EVENT`) |
| `add_item`, `use_item`, `remove_item`, `add_invisible_item`, `drop_item`, `take_item`, `resurrect_item` | 199, 81, 48, 25, 23, 2, 1 | an item's variable, sometimes a number ([inventory.md](../systems/inventory.md#the-commands)) |
| `set_view_clip` | 186 | two angles in degrees (`360,80`) |
| `animate_items`, `cursor_item` | 125, 64 | items and animations; an item, its state and a pointer |
| `display` | 122 | on or off, a panel, and a button's place ([inventory.md](../systems/inventory.md#the-panels)) |
| `add`, `sub`, `mul` | 116, 76, 3 | a variable, then the two operands |
| `call` | 70 | a number, an `[stest]` to run ([menus.md](../systems/menus.md)) |
| `sh_sprite_cursor` | 62 | a sprite and its frame for the pointer to carry, or nothing |
| `sh_play_movie` | 37 | a `.4xm` ([4xm.md](4xm.md), [movies.md](../systems/movies.md)) |
| `sh_play_music`, `sh_stop_music`, `sh_stop_sound` | 27, 32, 32 | a `.wav`, a volume not used, `0` to play it over and over |
| `set_puzzle`, `item_puzzle`, `create_puzzle` | 28, 26, 15 | a step and a value or an item; a status variable, a mode and the steps ([puzzles.md](../systems/puzzles.md)) |
| `break` | 23 | |
| `gauge_show`, `gauge_hide` | 10, 15 | a variable, the seconds and a warp; words not read ([timers.md](../systems/timers.md#the-gauge)) |
| `timer_start`, `timer_stop` | 9, 6 | a variable, the seconds, the target and two events; a variable ([timers.md](../systems/timers.md#the-timers)) |
| `griddlers_open`, `griddlers_draw`, `griddlers_click`, `griddlers_cheat`, `griddlers_close` | 1-2 each | a puzzle of its own, in one level ([puzzles.md](../systems/puzzles.md#the-griddlers)) |
| `cursor_set`, `cursor_load`, `cursor_mode`, `load_cursors`, `load_letters`, `save_context`, `load_context`, `main_menu`, `listen_anim`, `stop_listen_anim`, `exit_mouse_clip`, `mouse_clip`, `console_message`, `play_sound`, `set_jump_key`, `lock`, `unlock`, `end`, `end_script`, `exit_game` | 1-9 each | `lock` and `unlock` none ([inventory.md](../systems/inventory.md#the-commands)); `load_letters`, `main_menu` and `exit_game` none ([menus.md](../systems/menus.md)); `save_context` and `load_context` none ([saves.md](../systems/saves.md)) |

## In Reluva

`src/engines/phoenixvr/formats/script.cpp` reads a script into its
variables, warps, tests and their lines, the conditions nested
(`parseScript`), passing over and leaving out what the game does, and
fails, naming the line, on anything else;
`game/interpreter.cpp` runs them ([interpreter.md](../systems/interpreter.md)).
`reluva-tool phoenixvr script <script.lst>` prints a script as it was
read, and `reluva-tool phoenixvr script-check <game folder>` reads every
script, looks for each warp's files and for each name used as a variable
among those declared, and counts the commands.

## Sources and checks

- **Where the facts come from:** the scripts themselves, read as text.
- **How it was checked:** `reluva-tool phoenixvr script-check` reads
  every script of the English release without an error; the unit tests
  (`phoenixvr.unit.script`) cover each mark, both comments, the errors
  and the lines passed over; the lines passed over were seen in
  `game.exe` under emulation, which opened no movie from them and made
  no report (0x438750).

## Open questions

- Which lines go when an `[ifand]` inside another is left open: only a
  single one was tried.

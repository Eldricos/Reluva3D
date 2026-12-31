# The Haunting of Majesty Manor: how scripts work

> **Status:** partial · **Code:** none yet · **Checked against:** scripts of ours run in the original · **Confidence:** confirmed unless marked

## Overview

The game is written in TorqueScript, the language of Torque's engines. The
program gives scripts a set of classes, functions and methods, and does
nothing of the game by itself. Nearly all the scripts are compiled
([dso.md](../formats/dso.md)).

## How it works

### Values

Every value can be text, a whole number or a number with a fraction, and
becomes another kind where it's needed.

- **A variable keeps 32 bits:** its number is a 32-bit float (0x426694)
  and its whole number a 32-bit integer. After `$a = 16777217;`,
  `$a - 16777216` is 0. Sums being worked out keep 64 bits: `16777217 -
  16777216` is 1.
- **Text becomes a number** by its start: `"12abc" + 1` is 13. Text
  without one is 0. The number goes through 32 bits here too (0x4cdd6d).
- **A number becomes text** with six digits: `1/3` is `0.333333`, and
  999999.5 is `1e+006`. An exponent has three digits: `1e-010`.
- **Dividing by 0** gives `1.#INF` or `-1.#INF` as text. A remainder by 0
  is 0.
- **The numbers in the compiled scripts,** all 275, are exact in 32 bits.
- **`$=` compares text** with `A` to `Z` the same as `a` to `z`.

### Names

- **Functions and variables** are the same in capitals or not: `F(3)`
  calls `f`.
- **An array is a way to write a name:** `$i[1]` is `$i1`, and `$i[1,2]` is
  `$i1_2`.
- **A function that isn't there** is logged, gives an empty string, and
  the script goes on.

### Random numbers

The generator multiplies by 16807 (0x4b2a86) and keeps the remainder by
2147483647. With `n` its next number:

| Call | Gives | In the program |
|---|---|---|
| `getRandom(a, b)` | the lesser of the two, plus `n` % (their difference + 1) | 0x4ad151, 0x4abfbd |
| `getRandom(a)` | `n` % (`a` + 1); for less than 1, 0 *(from the code)* | 0x4ad116 |
| `getRandom()` | `n` / 2147483647 | 0x4abf8d |

After `setRandomSeed(1)`, four of `getRandom(1, 100)` give 8, 50, 74 and
59, and then `getRandom()` 0.532767.

### Scripts that are text

- **`main.cs`,** at the top of the game's folder, is the first script run:
  282 lines, with functions, a package, `if`, `for` and `switch$`. It reads
  the command line, and starts `common/` and then the game.
- **`common/preferences/prefs.cs`** is the settings, one to a line. The
  original writes it again, and compiles it.
- **What a button does** is text in its screen, 62 different ones, nearly
  all one call: `load_room(attic);`.

### What scripts use of the program

Counted in the game's own scripts, without Torque Game Builder's in
`common/`:

| | Used |
|---|---|
| Classes | 30 of the program's 181 |
| Functions | 31 |
| Methods | 63 |
| Fields | 172 |

- **Rooms:** `t2dStaticSprite`, `t2dImageMapDatablock`, `t2dSceneGraph`,
  `t2dParticleEffect`, `t2dSceneWindow`.
- **Screens:** `GuiControl` and controls for pictures (plain, in tiles,
  fading in), buttons (with pictures, with text), text (a line, a page, a
  list, a box to type in), sliders, check boxes, scrolling and windows;
  `GuiControlProfile`, `GuiCursor`.
- **Sounds:** `AudioProfile`, `AudioDescription`.
- **The rest:** `SimGroup`, `SimSet`, `ScriptObject`, `FileObject`,
  `Cipher`, `ActionMap`.

## In Reluva

Not started: [the plan](../PLAN.md#phases) has it in phase 5.
`reluva-tool tgb uses <game folder> [folder in it]` lists every class,
function, method and field that the scripts use and don't have themselves.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given; the
  scripts, read by a script of ours; the program's own list of its classes
  and functions, which it logs when asked.
- **How it was checked:** the original ran `main.cs` scripts of ours, and
  logged the values given here
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods)).

## Open questions

- **Where the random numbers start** when no script sets it.
- **When things scheduled for the same time run,** and how late.
- **The order of a group's objects** after one is taken out.

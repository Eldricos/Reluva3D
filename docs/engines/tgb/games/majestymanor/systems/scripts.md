# The Haunting of Majesty Manor: how scripts work

> **Status:** partial · **Code:** `src/engines/tgb/script/` · **Checked against:** scripts of ours run in the original · **Confidence:** confirmed unless marked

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

- **A number joined with others stays a number:** a function of the
  program that gives one, used in a sum, isn't made text on the way.
- **`-1` in a variable** is 4294967295 as a number, though its text is
  `-1`: `$a = ~0; echo($a + 0);` logs `4.29497e+009`. A field's whole number
  is the same.
- **A field** always keeps text.

### The language

What the compiler takes, tried a piece at a time:

- **Statements:** `if`, `else`, `for`, `while`, `do`, `switch`, `switch$`
  (which compares text) with `or` between cases, `break`, `continue`,
  `return`, `function`, `package`, `datablock`, and `new` for an object
  with fields and more objects in it.
- **`break` and `continue`** outside a loop do nothing.
- **Joining text:** `@`, and `SPC`, `TAB` and `NL`, which put a space, a
  tab or a new line between.
- **Text in single quotes** is tagged: a number in its place, after `\x01`.
- **`true` and `false`** are 1 and 0. Any other bare name is its own text.
- **`\c0` to `\c9`** are characters for colours, 1 to 14 without 8, 9,
  10 and 13. `\cr`, `\cp` and `\co` are 15 to 17.
- **An empty file,** or one with an error, doesn't run at all. The line of
  the first error is logged.

### Names

- **Functions and variables** are the same in capitals or not: `F(3)`
  calls `f`.
- **An array is a way to write a name:** `$i[1]` is `$i1`, and `$i[1,2]` is
  `$i1_2`.
- **`%` variables** are the running function's. A file run by `exec` and a
  text run by `eval` share those of what ran them. Outside every function
  there's one set, which lasts.
- **A function that isn't there** is logged, gives an empty string, and
  the script goes on. So does one with too many or too few arguments, if
  it's the program's; a script's own takes any number.
- **A function without `return`** gives the last text that it worked with.

### Objects

- **An object** has a number and may have a name; either finds it. The
  latest with a name is the one found.
- **`new`** makes the object, sets its fields, and then calls its `onAdd`.
  It joins the group it's written in, or else the one in
  `$instantGroup`.
- **`delete`** calls `onRemove`. A group deletes what it holds, the last
  first; a set only forgets it.
- **Methods** are looked for by the object's name, its `class`, its
  `superClass`, and then the program's class and those it comes from. Only
  a `ScriptObject` has the first three.
- **The first link lasts.** A `class` that is over one name can't be put
  over another while any object uses it: it's logged, and the object goes
  on with the first.
- **When an object goes,** each name lets go of its class, then
  `superClass`, then `ScriptObject`. One that isn't over that is logged,
  and tried with the next.
- **`Parent::f()`** calls what the running function stands in front of:
  the next name's, or the one that a package went over.
- **A set** holds an object once. `RootGroup` holds the rest, and has the
  number -1.

### Packages

- **`activatePackage`** puts a package's functions over those of the same
  names. The last put on is on top.
- **`deactivatePackage`** takes off those put on after it too.

### Calls for later

- **`schedule(ms, object, function, arguments...)`** and
  `object.schedule(ms, method, arguments...)` give the event's number.
- **Those due at one time** run in the order they were asked for.
- **While one runs,** `getSimTime` is the time it was due.
- **A call goes with its object.** One for an object that isn't there is
  never made, and its number is 0. With 0 for the object, it's made
  anyway.
- **A time below 0** never comes: the event stays pending.

### What's logged

A line for each thing wrong, after the script and the line in it: `f.cs
(12): Unknown command go.` The line is the one that the last mark passed
belongs to ([dso.md](../formats/dso.md)); outside functions, and after a
function's last mark, it's 0. A tab in a text is logged as `^`.

### Text functions

What's easy to get wrong:

- **Words** are split at a space, a tab or a new line, fields at a tab or
  a new line, records at a new line. Two in a row have an empty word
  between.
- **`getSubStr`, `strstr` and `strpos`** count from 0, and the last two
  give -1 for none. `strstr` tells capitals from small letters.
- **`getSubStr`** from past the end gives nothing. From below 0 it's logged
  too.
- **`export`** writes variables in order of name, text in quotes and
  numbers without. With none that match, it writes no file.
- **`findNextFile`** gives an empty text once at the end, then starts over.

### Random numbers

Each call draws one number, whatever it gives. The generator multiplies by 16807 (0x4b2a86) and keeps the remainder by
2147483647. With `n` its next number:

| Call | Gives | In the program |
|---|---|---|
| `getRandom(a, b)` | the lesser of the two, plus `n` % (their difference + 1) | 0x4ad151, 0x4abfbd |
| `getRandom(a)` | `n` % (`a` + 1); for less than 1, 0 | 0x4ad116 |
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

### The compiler

Reluva has its own, for scripts that are text. It makes the operations of
[dso.md](../formats/dso.md), one for one as the original's does:

- **Order.** Of a sum or a comparison, the right side is worked out first;
  of texts joined together, the left.
- **Each value is worked out as the kind that's wanted,** a whole number,
  a number or text: `1.5 | 0` never makes a text of either.
- **Loops** test at the top and again at the bottom.
- **Text and numbers** are kept once each, those in functions apart from
  those outside.
- **Marks for lines** are made only in functions. A statement's is the
  line of its `;`, or of its last word for a call, `++`, `--` and `new`.
- **An argument's name** is written down only if the file uses that name.
- **What looks wrong is logged** and compiled all the same: text in a sum,
  a value that no one uses.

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

In `src/engines/tgb/script/`:

| File | What |
|---|---|
| `tokens`, `parser`, `compiler` | A text to the code of a compiled script |
| `machine` | Runs the code: variables, functions, packages, calls for later |
| `objects` | Objects, sets, groups, `ScriptObject`, `FileObject` |
| `values`, `escapes`, `names` | Numbers and text, `\n` and the like, names without case |
| `files` | The game's files, and over them those the scripts write |
| `functions_*` | The program's functions |

- **An engine adds its own** functions, classes and methods to a
  `Machine`, as `functions_*` do, and moves its time on with `advance`.
- **`reluva-tool tgb run <game folder> <script in it> [milliseconds]
  [folder to write to]`** runs a script and prints its log. On the game's
  `main.cs` it goes through the start-up until the window is wanted, which
  is phase 6 of [the plan](../PLAN.md#phases).
- **`reluva-tool tgb script <file>`** lists the code of either kind.
- **No script does harm:** functions within one another stop at 500 deep,
  a script that never ends can be given up on, and files are written only
  to a folder of Reluva's.
- **`reluva-tool tgb uses <game folder> [folder in it]`** lists every
  class, function, method and field that the scripts use and don't have
  themselves.

What differs is in [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** the program, at the addresses given; the
  scripts, read by a script of ours; the program's own list of its classes
  and functions, which it logs when asked; and above all scripts of ours,
  which the original compiled and ran.
- **The compiler** was checked on 5,103 random scripts and 1,200 or so
  written for one thing each: the operations, line marks and messages are
  the original's in all but those in
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md). So are they for the
  game's `main.cs` and `prefs.cs`.
- **The machine** was checked by its log: some 400 lines written for one
  thing each, and random programs. Of the last 2,000 of those, all log the
  same but one, which crashes the original.
- **Damaged code** does no harm: 16,000 damaged scripts were run in a
  build that finds wrong uses of memory.
- **Those that stay as tests** are in `tests/engines/tgb/data/scripts/`,
  with the original's logs ([TESTING.md](../TESTING.md#unit-tests)).

## Open questions

- **Where the random numbers start** when no script sets it.
- **How late calls run** when a picture takes long to draw.
- **The order of an object's own fields** when a script lists them.

# The Haunting of Majesty Manor: compiled scripts (`.dso`)

> **Status:** decoded · **Code:** `src/engines/tgb/formats/script.cpp` · **Checked on:** the CD release's 138 files, every one read to its end · **Confidence:** layout confirmed; operations from the code

## Overview

A `.dso` is a TorqueScript file compiled for a small stack machine in the
program. The game's screens (`.gui.dso`) and its levels (`.t2d.dso`) are
scripts too, whose objects are made as the script runs. The name is the
script's with `.dso` after it: `rooms.cs.dso` is `rooms.cs`.

| Where | Files |
|---|---|
| `ghost_hunter/` | 94: the game's own |
| `common/` | 44: Torque Game Builder's own, which the game starts with |

When a script is asked for, its `.dso` is run unless its version isn't
0x24, or the script's text is there too and is the newer of the two
(0x42c090 on).

## Layout

| Size | Field |
|---|---|
| u32 | Version, 0x24 |
| u32, then as many bytes | Strings, each ended by a 0: names, and the text used outside functions |
| u32, then as many bytes | Strings used in functions |
| u32, then as many f64 | Numbers used outside functions |
| u32, then as many f64 | Numbers used in functions |
| u32 | Codes, how many |
| u32 | Line marks, how many |
| (varies) | The codes: a byte each, or 0xff and a u32 for a code of 255 or more |
| 2 x u32 each | The line marks: a line of the script, and the place in the code that its statement starts at. Only statements in functions have one |
| u32 | Names, how many, then each name's record |

The files together hold 603,070 codes and 5,239 line marks.

### Names

The codes hold 0 wherever a name goes. A record says which name it is and
where to put it:

| Size | Field |
|---|---|
| u32 | The name's offset in the first strings |
| u32 | Places, how many |
| u32 each | The places, as numbers of codes from the first |

**An offset past the strings' end** is an argument that its function never
uses: the compiler didn't write its name down. The scripts have 20, all in
functions' declarations.

### Codes

An operation is a code from 0 to 79, followed by its operands, a code
each. An offset or a number's index is into the functions' tables from a
function's start to its end, and into the others elsewhere. A place is
counted in codes from the file's first.

## Behaviour

The program runs the codes in one function (0x426bbf, its table of
operations at 0x427de1). An operation over 79 ends the script, as 11 does.

### What it keeps

- **Three stacks:** 64-bit integers (0x70c420), 64-bit floating-point
  numbers (0x70a420) and strings (0x70e428). Integers and numbers have
  1,024 places each.
- **A variable, an object and a field** that the next operations work on,
  and an index for the field.
- **The groups being made,** on the integer stack: the objects inside an
  object's braces go into it.

### The operations

"Top" is the last thing put on a stack, and "second" the one before.
"Takes" removes them. The left side of a sum or a comparison is the top,
as the right side is worked out first.

| Code | Operands | What it does |
|---|---|---|
| 0 | name, namespace, package, whether it has a body, the place after it, how many arguments, each one's name | Declares a function, and goes on after it. The function starts after the last name |
| 1 | the parent's name, whether it's a datablock, the place to go if it can't be made | Makes an object from the class, name and values on the string stack. A datablock whose name exists already is used again |
| 2 | whether it's outside every other object | Registers the object, and puts it in the group whose braces it's in, or in the one `$instantGroup` names |
| 3 | whether it's outside every other object | Ends the object's contents. Outside every other, its number stays on the integers |
| 4, 6 | place | Takes a number: goes there if it's 0; if it isn't |
| 5, 7 | place | The same with an integer |
| 8, 9 | place | Goes there if the integer is 0; if it isn't. Takes it only when it doesn't go |
| 10 | place | Goes there |
| 11 | | Ends the function or the script |
| 12 to 17 | | Takes two numbers, and gives 1 or 0 as an integer: `==`, `>`, `>=`, `<`, `<=`, `!=` |
| 18, 20, 21 | | Integers: `^`, `&`, `\|` |
| 19 | | Integers: the remainder, with the left side's sign. 0 if the right side is 0 |
| 22, 24 | | An integer: 1 if it's 0, else 0; every bit turned over |
| 23 | | Takes a number, and gives the integer 1 if it's 0, else 0 |
| 25, 26 | | Integers: shifted right, keeping the sign; shifted left |
| 27, 28 | | Integers: 1 if both aren't 0; if either isn't |
| 29 to 32 | | Numbers: `+`, `-`, `*`, `/` |
| 33 | | A number, its sign changed |
| 34, 35 | name | Chooses a variable; 35 makes it if there's none |
| 36, 37 | | The same, by the name on the strings: an array's |
| 38, 39, 40 | | Puts the variable on the integers, the numbers, the strings. With no variable: 0, 0, an empty string |
| 41, 42, 43 | | Sets the variable from the top of the integers, the numbers, the strings, which stays |
| 44 | | Chooses the object named, or numbered, by the top string |
| 45 | | Chooses the object being made |
| 46 | name | Chooses a field, with no index |
| 47 | | Sets the field's index from the top string |
| 48, 49, 50 | | Puts the field on the integers, the numbers, the strings. With no object: 0, 0, an empty string |
| 51, 52, 53 | | Sets the field from the top integer, number, string, which stays |
| 54, 55 | | Puts the top string on the integers, on the numbers |
| 56 | | Nothing: a string's value isn't wanted |
| 57, 58 | | Takes a number, and puts it on the integers, its fraction cut off; on the strings |
| 59 | | Takes a number |
| 60, 61 | | Takes an integer, and puts it on the numbers; on the strings |
| 62 | | Takes an integer |
| 63 | number | An integer: the operand |
| 64 | index | A number: the table's |
| 65 | offset | A string: a number given to the text, which replaces the text in the table the first time. The operation then becomes 66 |
| 66 | offset | A string: the table's |
| 67 | name | A string: the name |
| 68 | name, namespace, kind | Finds the function, then calls it as 69 does, and becomes 69 |
| 69 | name, namespace, kind | Calls a function. Its arguments are the strings since 78. Kind 0 is a function, 1 a method of the object that's the first argument, 2 the function that the one running stands in front of (`Parent::`) |
| 70 | | Starts a new string after the top one |
| 71 | character | The same, with the character added to the top one first |
| 72 | | The same, with `_`: the parts of an array's name |
| 73, 77 | | The same, with a 0. 77 also ends a call's argument |
| 74 | | Joins the top string to the one before |
| 75 | | Goes back to the one before, dropping the top one |
| 76 | | Compares the top two strings, `A` to `Z` the same as `a` to `z`, and gives an integer: 1 if they're the same |
| 78 | | Starts a call's arguments |
| 79 | | A debugger's stop |

- **A call's answer** goes to the stack that the next operation (54, 55 or
  56) would move it to, and that operation is passed over.
- **What the values are,** and how one kind becomes another, is in
  [scripts.md](../systems/scripts.md#values).
- **What goes wrong is logged,** and the script goes on: a function or an
  object that isn't there, a wrong number of arguments. The call then
  gives an empty string.
- **The game's scripts use 62 operations,** and all the scripts 67. None
  uses 18, 20, 21, 24 to 28, 51, 57, 60, 72 or 79.

## In Reluva

`CompiledScript` reads a file, and takes its code apart into operations.
It refuses a file with anything missing or left over, and code with an
unknown operation, a jump into the middle of one, or a name that isn't
there anywhere but in a function's arguments.

- `reluva-tool tgb script <file>` prints a script's code, with the names
  of the operations in `script.h`; the data viewer's scripts page shows
  the same.
- `Machine` runs it, and `compileScript` makes the same from a text
  ([scripts.md](../systems/scripts.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** the files, compared, for the layout. The
  program for the operations, each read from its own part of the
  interpreter, and named here in words of our own.
- **How it was checked:** Reluva reads every file to its last byte, and
  finds the same 442,153 operations as a separate script of ours. Every operation starts where the one before ends, and every jump
  and name falls where one can. Operations 12, 18 to 21, 24 to 26, 32, 36,
  43 and 76 were tried in the original by a script of ours, and gave what
  the table says. The rest, but for 27, 28 and 79, which the compiler
  never makes, are used by scripts that log the same in
  both ([scripts.md](../systems/scripts.md#sources-and-checks)).

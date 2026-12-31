# Game++: scripts (`code.bin`)

> **Status:** partial · **Code:** none yet · **Checked on:** US retail 1.0, all 1,671 scripts · **Confidence:** confirmed unless marked

## Overview

One of Game++'s objects is a folder in the main archive, and its script is
the folder's `code.bin`; `info.pro` beside it gives its id, its parent's
(`inheritID`) and the events it answers. What the scripts do and how they
run is in [scripts.md](../systems/scripts.md).

## Layout

All numbers are little-endian, 4 bytes unless said.

### Sections

A script lists, each with a count: its enumerations; its threads; its
variables, each with a type, a first value and a name; the files it uses,
by name; and its blocks of code. Their records aren't all worked out.

### A block of code

| Size | Field |
|---|---|
| 4 | N, the number of lines |
| 4 | Where the first line starts |
| 4 | The block's length |
| 4 | 0 |
| 4 × N | Where each line starts |
| | The lines |

Lengths and places are in 4-byte units, places from the first of the N.

### A line

| Size | Field |
|---|---|
| 2 | Flags; not worked out |
| 2 | The line's length in 4-byte units, in the low 6 bits; the others not worked out |
| 4 | Library: whose line it is ([scripts.md](../systems/scripts.md#libraries)) |
| 4 | Command: its group in the high half, its number in the low |
| | Its arguments |

The language's own lines are libraries too, their command 0 or a value of
their own *(inferred)*:

| Library | Line |
|---|---|
| `0x80`, `0x81` | NOOP (a blank line), Comment (a length in a byte, then its text) |
| `0x82` to `0x85` | Assert, Call Parent, Stop, Set |
| `0x88`, `0x89` | And, Or |
| `0x8b` to `0x8d` | Wait Forever, Wait, Wait If |
| `0x9c` to `0x9f` | If, Else, ElseIf, EndIf |
| `0xa4`, `0xa5`; `0xa8`, `0xa9` | While, EndWhile; Do, Until |
| `0xaa` to `0xad` | Loop Var, Loop Forever, Loop, EndLoop |
| `0xb0`, `0xb1` | For, EndFor |
| `0xb4` to `0xba` | Switch, Case, Case Range, Or Case, Or Case Range, DefaultCase, EndSwitch |

### An argument

An argument is a part of 3 words, or an operator's: the 3, a fourth that
names it, and its own arguments *(inferred)*.

| Word | What |
|---|---|
| 1 | In the low 12 bits, the library that reads the part (0x506161); in the 4 above, which of the program's quick ways to read it (0x7c45d8): 1 a variable or a structure, 2 a Const, 3 a Value, 0 none; in the high half, its type for a Value or a Const, else which it is *(inferred)* |
| 2 | For a Value, the value: `0x20d3020 0x40000000` is the Float 2.0; for a variable, 0 |
| 3 | `0xffffffff` for a Value; for a variable, which it is in its list *(guessed)* |
| 4 | An operator: its library in the high half, its number in the low (0x6104e0) |

The program writes in some of these words as it runs: a Const's third
becomes an address.

## In Reluva

No reader yet. A listing of the scripts is planned with the data viewer's
pages, and running them after it ([PLAN.md](../PLAN.md)).

## Sources and checks

- **Where the facts come from:** the scripts compared with each other, the
  libraries `focom.exe` registers, and the calls it makes as it runs
  ([hosting.md](../systems/hosting.md)).
- **How it was checked:** a sweep for blocks over all 1,671 scripts finds
  9,869 with 162,970 lines, each line starting where its block says. If and EndIf come out
  as many (8,721), and so do Switch, While, For, Do and their ends. Of
  9,620 different calls the program made from the menus into the first
  mission, 7,265 have the arguments of a line in their object's own
  script, 1,329 of one in a parent's, and 461 differ in a word or two.
- **Confidence:** confirmed for the blocks and lines; inferred and guessed
  where marked.

## Open questions

- 565 of those calls aren't in any block the sweep finds, so some blocks
  start in another way.
- One EndLoop fewer (1,599) than there are loops (1,600).
- The sections' records, the flags, and a length's high bits.

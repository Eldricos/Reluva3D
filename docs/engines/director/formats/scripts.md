# Director: scripts (`Lctx`, `Lnam`, `Lscr`)

> **Status:** partial · **Code:** `src/engines/director/formats/script.cpp` · **Checked on:** Battlegammon's 103 scripts, 191 handlers (Director 6) · **Confidence:** layout confirmed; the instructions' meanings published unless marked

## Overview

Lingo is compiled when a movie is saved. In a protected file only the
compiled form is left, but with every name in it: handlers, parameters,
variables, properties. All numbers are big-endian.

## Layout

### `Lctx`: the scripts of a file

| Offset | Size | Field |
|---|---|---|
| 8 | 4 | how many scripts there is room for |
| 16 | 2 | where the list starts |

Each record is 12 bytes, with the script's chunk at offset 4, or a number
below 1 for none. A script's number is its place in the list, from 1, and
a member names its script by it
([cast-members.md](cast-members.md#the-common-part)).

### `Lnam`: the names

The count is at offset 18, and where they start at 16. Each is a length
byte and its text. A script gives a name by its place in the list, from 0.

### `Lscr`: a script

| Offset | Size | Field |
|---|---|---|
| 38 | 4 | flags: 2 in the movie scripts, whose handlers every script can call |
| 60 | 2, 4 | the script's properties: how many, and where their names are |
| 66 | 2, 4 | its global variables |
| 72 | 2, 4 | its handlers |
| 78 | 2, 4 | its literals |
| 84 | 4, 4 | the literals' values: size, place |

Places are from the chunk's start.

A handler's record is 42 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | its name |
| 4 | 4, 4 | its instructions: size, place |
| 12 | 2, 4 | its parameters: how many, and where their names are |
| 18 | 2, 4 | its local variables |

A literal is a 4-byte kind and a 4-byte place among the values. All 293
in these files are of kind 1, text: a 4-byte length with a zero at the
end counted. Kind 4 is a whole number and 9 a decimal *(published)*.

### Instructions

One byte says which it is and how long its operand is: none below 0x40;
one byte from 0x40, two from 0x80, four from 0xc0. The same instruction
has the same low six bits in the last three ranges, so 0x57 and 0x97 both
call a handler by name.

It is a stack machine. The 47 instructions in these files, by their
one-byte form:

| Byte | What it does |
|---|---|
| 0x01 | return |
| 0x03, 0x41, 0x44, 0x45 | push 0, a small number, a literal, a symbol |
| 0x04 to 0x06, 0x09 | multiply, add, subtract, change the sign |
| 0x0a | join two texts |
| 0x0c to 0x10 | compare: below, not above, not equal, equal, above |
| 0x12 to 0x14 | and, or, not |
| 0x17 | take a chunk of a text (characters, words, items, lines) |
| 0x1e, 0x1f | make a list, a property list, from what was pushed |
| 0x42, 0x43 | gather arguments for a command, for a function |
| 0x46, 0x5b | push a variable's name; delete a chunk of its text |
| 0x49 to 0x4c | push a global, a property, a parameter, a local |
| 0x4f to 0x52 | set one of the same four |
| 0x53, 0x55 | jump on; jump on if false |
| 0x54 | jump back: the end of a loop |
| 0x56 | call a handler of the same script, by its place there |
| 0x57 | call by name: a handler, or a command of Director's or an Xtra's |
| 0x58 | call an object's handler |
| 0x5c, 0x5d | get, set a property of Director's (a sprite's, a member's, the system's), by a number |
| 0x5f | get a property of the movie, by its name |
| 0x61, 0x62 | get, set a property of an object, by its name |
| 0x64, 0x65 | copy a value from the stack; drop some |
| 0x66 | push the value of a function without arguments: `the frame` |

Operands:

- **A literal, a parameter or a local** is given by its place times 8.
- **A jump** counts from its own first byte, forwards or, for 0x54, back.
- **A one- or two-byte number** pushed is signed.

## In Reluva

`src/engines/director/formats/script.cpp` (`ScriptList`) reads a file's
scripts into handlers of instructions, each operand made into what it
stands for: a name, a literal, the instruction a jump goes to. A script is
refused if any of these isn't there, so what runs it needn't look. An
instruction that isn't known is kept, to be reported when a script comes
to it. What runs them is in [lingo.md](../systems/lingo.md).

`reluva-tool director scripts <file> [handler]` lists them, and
`reluva-viewer` shows them, in words of our own for each instruction.

## Sources and checks

- **Where the facts come from:** the seven of Battlegammon's files that
  have scripts. Team Earthquake's description
  ([movies.md](movies.md#sources-and-checks)) has the same tables. What
  each instruction does is general knowledge of Lingo's bytecode, which
  the [Archive Team's page](http://fileformats.archiveteam.org/wiki/Lingo_bytecode)
  and others publish; no one of them was followed line by line, and none
  was found to describe the whole of version 6's.
- **How it was checked:** all 191 handlers, 11,547 bytes, read to their
  end, which is a return in each. Every jump lands on an instruction, and
  every name, literal, parameter and local is there. Each handler then
  reads as sense; run, they work Battlegammon's menus and boards
  ([lingo.md](../systems/lingo.md#sources-and-checks)). `director.unit.script` reads scripts made in code, whole,
  cut at each byte and damaged.

## Open questions

- Which property each number of 0x5c and 0x5d stands for, beyond the few
  these scripts use ([lingo.md](../systems/lingo.md#numbered-properties)).
- What the rest of an `Lscr` header and of a handler's record hold.
- Whether a movie saved by another version has its operands times 8.

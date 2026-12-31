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
| 4 | Type: whose command it is |
| 4 | Command, of that type |
| | Its arguments |

Some types aren't commands:

| Type | What |
|---|---|
| `0x80` | A blank line |
| `0x81` | A comment: a length in a byte, then its text |
| `0x9c`, `0x9f` | A condition's start and end *(inferred)*: 8,721 of each |
| `0x9d` | Its "else" *(inferred)* |
| `0xa4`, `0xa5` | Another pair, 1,035 of each; a loop or a choice *(guessed)* |
| `0xb4`, `0xba` | Another, 691 of each *(guessed)* |

## In Reluva

No reader yet. A listing of the scripts is planned with the data viewer's
pages, and running them after it ([PLAN.md](../PLAN.md)).

## Sources and checks

- **Where the facts come from:** the scripts compared with each other, and
  with the commands' names in `focom.exe`.
- **How it was checked:** a sweep for blocks over all 1,671 scripts finds
  9,869 with 162,970 lines, each line starting where its block says.
- **Confidence:** confirmed for the blocks and lines; inferred and guessed
  where marked.

## Open questions

- How an expression's parts are packed in a line's arguments.
- Which command each type and number names.
- The sections' records, the flags, and a length's high bits.

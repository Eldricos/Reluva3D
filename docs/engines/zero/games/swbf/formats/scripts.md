# Star Wars Battlefront: scripts (`scr_`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, all 151 scripts · **Confidence:** confirmed unless marked

## Overview

The menus and the missions are run by scripts in Lua 4.0, compiled to its
bytecode: 49 in `common.lvl`, 58 in `shell.lvl` and one in each of
`mission.lvl`'s 44 nested levels.

## Layout

A script is a chunk of a [`ucfb` file](ucfb.md):

| Chunk | Holds |
|---|---|
| `NAME` | Its name, ending in 0 |
| `INFO` | Not worked out |
| `BODY` | A compiled Lua chunk |

### The bytecode's header

The same in all 151:

| Offset | Bytes | Field, as Lua 4.0 writes it |
|---|---|---|
| 0 | `1b 4c 75 61` | Escape, `Lua` |
| 4 | `40` | Version 4.0 |
| 5 | `01` | Little-endian |
| 6 | `04 04 04` | The sizes of an int, a size_t and an instruction |
| 9 | `20 06 09` | An instruction's bits, its operation's and its B operand's |
| 12 | `04` | The size of a number: 32-bit floats, where Lua's default is a double |
| 13 | `85 cd 95 4d` | The number Lua tests that with, about 3.14159e8 |

## Behaviour

The program names the functions it gives scripts: 452 start with
`ScriptCB_`, the menus' among them (`ScriptCB_AddIFScreen`), and the
missions' have plain names (`AddUnitClass`, `SetReinforcementCount`).

## In Reluva

Not read yet: [phase 6](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files, and the strings of
  `Battlefront.exe`, which name Lua 4.0.1. The header's fields are Lua
  4.0's *(published)*.
- **How it was checked:** every script's first 24 bytes compared; the
  test number read as a float.

## Open questions

- What `INFO` holds.
- Whether the program changed Lua beyond its numbers.

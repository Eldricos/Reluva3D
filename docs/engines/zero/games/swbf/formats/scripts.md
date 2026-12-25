# Star Wars Battlefront: scripts (`scr_`)

> **Status:** decoded · **Code:** `src/engines/zero/script/host.cpp`, `third_party/lua/` · **Checked on:** English 1.0, all 151 scripts · **Confidence:** confirmed unless marked

## Overview

The menus and the missions are run by scripts in Lua 4.0, compiled to its
bytecode: 49 in `common.lvl`, 58 in `shell.lvl` and one in each of
`mission.lvl`'s 44 nested levels.

## Layout

A script is a chunk of a [`ucfb` file](ucfb.md):

| Chunk | Holds |
|---|---|
| `NAME` | Its name, ending in 0 |
| `INFO` | One byte, 1 in all 151; what it says isn't known |
| `BODY` | A compiled Lua chunk, then a 0 |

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
missions' have plain names (`AddUnitClass`, `SetReinforcementCount`):
[battles.md](../systems/battles.md#what-a-missions-script-sets-up).

- **Running one:** `ScriptCB_DoFile` finds a script by its name's hash,
  runs it, and clears up what the scripts no longer use (0x42ec30). The
  menus' first is `shell_interface`.
- **Lists of over 37 items** are built 37 at a time, where Lua's own
  compiler does 64: Lua divides its `MAXSTACK` by 4 for it, so that was 150
  or 151 here. The program multiplies by 37 for each part of one
  (0x59d6f0). With 64, the credits lose most of their lines.
- **True and false:** Lua 4 has neither. A script's yes is anything but
  `nil`, and the program gives 1 or `nil`.
- **An error** ends what the program called, and the game goes on. Some
  scripts have errors of their own: with the mouse just over *Back*, an
  arrow key looks for that button in a list it isn't in.

## In Reluva

`ScriptHost` runs them in Lua 4.0.1 itself, in `third_party/lua/`, set to
floats and that `MAXSTACK`, and changed to read a 32-bit system's bytecode
on a 64-bit one. It gives them the program's functions
([interface.md](../systems/interface.md)), keeps what went wrong and logs
it. Only a script's own maths and texts are there from Lua's library:
nothing that reaches files.

## Sources and checks

- **Where the facts come from:** the files, and the strings of
  `Battlefront.exe`, which name Lua 4.0.1. The header's fields are Lua
  4.0's *(published)*.
- **How it was checked:** every script's first 24 bytes compared; the
  test number read as a float; every script read by Lua, and those of the
  menus run ([TESTING.md](../TESTING.md)).

## Open questions

- What `INFO`'s byte says.
- Whether the program changed Lua beyond its numbers and `MAXSTACK`.

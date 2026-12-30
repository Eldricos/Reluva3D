# Battleship: Surface Thunder: the command tables (`.sai`)

> **Status:** partial · **Code:** none yet · **Checked on:** the English 1.0 release's `Data.mgf`: its four `.sai`, read to their ends · **Confidence:** confirmed unless marked

## Overview

A `.sai` lists the commands one kind of script ([gle.md](gle.md))
can use: each command's name, a line saying what it does, how many
ways it can branch and what its two numbers are. `Data.mgf`
([mgf.md](mgf.md)) has four:

| File | Commands | For |
|---|---|---|
| `supreme.sai` | 122 | Arcade's missions' objects |
| `classic.sai` | 29 | Classic's computer player |
| `mission.sai` | 15 | Arcade's order of missions |
| `femake.sai` | 21 | The menus, though no menu has a script in 1.0 |

The program loads each as a command table, and gives each command it
handles its code by name (0x440660); a script's nodes name their
commands, which are looked up in its table. The descriptions are the
game's own words for the commands (`MAX RESCUE`: "branch (y) if
rescued more than number"). What each command does is in
[scripts.md](../systems/scripts.md).

## Layout

All numbers little-endian.

### The header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 0x821f3c5b, which the program checks (0x44021f) |
| 0x04 | 4 | 0x10000 in all four; read with the first, never looked at |
| 0x08 | 4 | The command count |

### The commands

From 0x0c, the commands, 0xac bytes each, to the file's end:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | Flags: 1 in all; 2 also in those that stop a script, 4 in one that ends a run after it (below) |
| 0x04 | 15 | The name, null-ended (`START`, `MAX RESCUE`) |
| 0x13 | 128 | What it does, null-ended text |
| 0x93 | 4 | The branches: 0, 1 or 2 |
| 0x97 | 4 | What the first number is (below) |
| 0x9b | 4 | What the second number is |
| 0x9f | 8 | 0, then 1 or 2 at 0xa7 |
| 0xa8 | 4 | A word the program writes the command's code over |

The words at 0x97 and 0x9b say what the command's two numbers are.
The program itself reads them only to log a script's run (0x4402d0,
when its log is on): a number whose kind is 0 is logged as "none",
any other with `%d`. What each kind means is from the commands'
descriptions, checked against how their handlers use the number:

| Value | The number is | As its handlers use it |
|---|---|---|
| 0 | Not used | |
| 1 | On or off | `SHOWGRP` (0x407ae0) shows its group when it isn't 0, hides it when it is |
| 2 | A percent | `RANDOM` (0x440880) answers 1 when `rand() % 100` is below it |
| 3 | A number | `MAX RESCUE` compares it with the rafts delivered, `GC SET` (0x4082f0) stores it, `SHOWGRP` matches it with objects' groups (+0xc8) |
| 4 | A flag of the script's own | `FLAG SET`, `FLAG CLR` and `FLAG IF` (0x440920 to 0x440960) take it as the number of one of the script's 20 flags |
| 5 | A label | `GOTO` (0x4408e0) looks it up in the script's label table |
| 6 | A variable's number | Which variables the command says (below) |
| 7 | A kind of thing, by its table | `ISCLASS` (0x406ad0) compares it with a unit's class (+0x18); for `CAN FIT` it is one of the five ships, and for `mission.sai`'s commands a mission's number |

A kind-6 number names a variable, whichever set its command works on.
In `supreme.sai`, sets of 20:

- A unit: the script's unit variables, words at +0x178 of its state
  ([gle.md](gle.md#objects-scripts)), each pointing at an object.
  `GETSELF` (0x4067d0) puts the script's own object in one, `GET PLR`
  (0x407a10) the player's ship (0xbb41e8), and `IS ALIVE`
  (0x406790), `ISCLASS` and the like read one; `SEARCH` and
  `ENCOUNTER` put what they find in one, by their descriptions.
- A waypoint: the script's waypoint variables, at +0x1c8 of its
  state; `NEXT WPT` (0x405f60) moves one on to the next waypoint of
  its group.
- A global flag: words at 0xc74404, shared by every script (`GL SET`,
  0x406320; `GL IF`; `GL CLR`).
- A global counter: words at 0xc74454 (`GC SET`; `GC INC`, 0x408310;
  `GC DEC`; `GC LESS`).

So the number is never a unit's own number; one is fetched into a
variable first (`GETSELF`, `GET PLR`, `GET SHIP` by its id). In
`classic.sai` a variable is a spot, a player and a cell, or a player
([scripts.md](../systems/scripts.md#classics-computer-player)).

Not every command does something: `SPEED` and `MAPVIEW` are given
0x401d20, which only answers 1, and `ZIGZAG`, `FIREPOWER` and
`HIDEFLIP` no code at all, as `START`, `END` and `LABEL` have none.

Flag 2 is on `END` ("Stops IP execution") in all four, and in
`supreme.sai` on `GAMEWIN`, `GAMELOSE`, `KILL` ("remove (current)
unit object from game"), `NXTCHKPT` ("Loads the next checkpoint
mission") and `SINK`. Flag 4 is only on `classic.sai`'s `FIRE LOC`,
so the computer fires once a run.

The byte at 0xa7 is 2 in `START` and `END` and 1 in the commands
every table has and a few others (`DELAY`, `ECOUNT`, `ITERATE`,
`GAMEWIN`, `GAMELOSE`; `MISSION`, `WIN`, `LOSS`); the program never
reads it. The words at 0xa8 go up by 0xac from one command to the
next (0x554804, 0x5548b0 and so on), as if they were where the tool
that wrote the file kept each command *(inferred)*.

## Behaviour

The loader (0x4401e0) checks the first word, reads the count, and
makes room for one command more than that, zeroed: the empty one ends
a search by name. It reads the commands in as they are and sets each
one's code, the word at 0xa8, to 0x44cb30 (0x440298), which the
script runner takes as answering 1 without calling it (0x44070a); the
commands the program handles are then given their own (0x440660).
The program reads only the flags, the names, the branches and the two
kinds, those last to log a run. With 2 branches a command
goes on by its answer, 1 or 2; with 1 it always goes the first way; with 0 the
script goes back to its start (0x4407f0). A script stops for the
frame on reaching a command with flag 2, before running it (0x44077b):
how that goes on is in [gle.md](gle.md#how-a-script-runs).

## In Reluva

Nothing reads the format yet.

## Sources and checks

- **Where the facts come from:** the files' bytes; the code that
  loads the tables, binds the commands' handlers and runs the
  scripts, and the handlers named above, read with `reluva-tool
  pe-disasm`.
- **How it was checked:** each file read to its end, its count of
  0xac-byte entries after its header exactly; every name the program
  binds found in the table it binds it in; the commands' answers and
  branches in `supreme.sai` match what the second mission's scripts
  did.

## Open questions

- What the second word and the byte at 0xa7 meant to the tool that
  wrote the files: the program reads neither.

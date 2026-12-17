# Battleship: Surface Thunder: the scripts' commands (`.sai`)

> **Status:** partial · **Code:** none yet · **Checked on:** the English 1.0 release's `Data.mgf`: its one `.sai`, `supreme.sai`, read to its end · **Confidence:** confirmed unless marked

## Overview

`supreme.sai`, in `Data.mgf` ([mgf.md](mgf.md)), lists the 122
commands the mission scripts ([gle.md](gle.md)) can use: each
command's name, a line saying what it does, how many ways it can
branch and what its two numbers are. The program loads it as its
command table, and gives each command it handles its code by name
(0x440660); a script's nodes name their commands, which are looked up
in it. Its descriptions are the game's own words for the commands
(`MAX RESCUE`: "branch (y) if rescued more than number").

## Layout

All numbers little-endian.

### The header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 0x821f3c5b |
| 0x04 | 4 | 0x10000 |
| 0x08 | 4 | The command count, 122 |

### The commands

From 0x0c, the commands, 0xac bytes each, to the file's end:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | Flags: 1 in all; 2 also in the six that stop a script (below) |
| 0x04 | 15 | The name, null-ended (`START`, `MAX RESCUE`) |
| 0x13 | 128 | What it does, null-ended text |
| 0x93 | 4 | The branches: 0, 1 or 2 |
| 0x97 | 4 | What the first number is (below) |
| 0x9b | 4 | What the second number is |
| 0x9f | 13 | 0, then 1 or 2 at 0xa7 and other bytes at 0xa8 to 0xab |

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
| 7 | A class of object | `ISCLASS` (0x406ad0) compares it with a unit's +0x18 |

A kind-6 number names a variable, whichever set of 20 its command
works on:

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
variable first (`GETSELF`, `GET PLR`, `GET SHIP` by its id).

Not every command does something: `SPEED` and `MAPVIEW` are given
0x401d20, which only answers 1, and `ZIGZAG`, `FIREPOWER` and
`HIDEFLIP` no code at all, as `START`, `END` and `LABEL` have none.

The six with flag 2 are `END` ("Stops IP execution"), `GAMEWIN`,
`GAMELOSE`, `KILL` ("remove (current) unit object from game"),
`NXTCHKPT` ("Loads the next checkpoint mission") and `SINK`.

## Behaviour

The program keeps the table as it is in the file, from 0x0c
*(inferred)*, and writes each command's code over its bytes at 0xa8
(0x4406a0); a command given none runs 0x44cb30, which the script
runner takes as answering 1 (0x44070a). With 2 branches a command
goes on by its answer, 1 or 2; with 1 it always goes the first way; with 0 the
script goes back to its start (0x4407f0). A script stops for the
frame on reaching a command with flag 2, before running it (0x44077b):
how that goes on is in [gle.md](gle.md#how-a-script-runs).

## In Reluva

Nothing reads the format yet.

## Sources and checks

- **Where the facts come from:** the file's bytes; the code that binds
  the commands' handlers and runs the scripts, and the handlers named
  above, read with `reluva-tool pe-disasm`.
- **How it was checked:** the file read to its end, 122 entries of
  0xac bytes after its header exactly; the commands' answers and
  branches in it match what the second mission's scripts did.

## Open questions

- The header's first two words, and the bytes from 0xa7 in each
  command.
- The 35 names the program gives code to that aren't in the file
  (`IS HIT`, `IS SUNK`, `SRCH LEFT` and the like), Classic's
  computer player's by their names *(guessed)*, and where their table
  comes from.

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

The words at 0x97 and 0x9b, read from the descriptions of the
commands that have them *(inferred)*:

| Value | The number is |
|---|---|
| 0 | Not used |
| 1 | On or off (`ZIGZAG`'s "0-off 1-on", `SHOWGRP`'s "show-TRUE/hide-FALSE") |
| 2 | A percent (`RANDOM`, `DAMAGE`) |
| 3 | A count or a number (`MAX RESCUE`, `SHOWGRP`'s group) |
| 4 | A flag (`FLAG IF`, `FLAG SET`, `FLAG CLR`) |
| 5 | A label (`GOTO`, `LABEL`) |
| 6 | A unit (`SEARCH`'s "parm2=found unit", `ISCLASS`) |
| 7 | A class of object (`CREATE`, `ISCLASS`) |

The six with flag 2 are `END` ("Stops IP execution"), `GAMEWIN`,
`GAMELOSE`, `KILL` ("remove (current) unit object from game"),
`NXTCHKPT` ("Loads the next checkpoint mission") and `SINK`.

## Behaviour

The program keeps the table as it is in the file, from 0x0c
*(inferred)*, and writes each command's code over its bytes at 0xa8
(0x4406a0); a command given none runs 0x44cb30, which the script
runner takes as answering 1 (0x44070a). With 2 branches a command goes on by its
answer, 1 or 2; with 1 it always goes the first way; with 0 the
script goes back to its start (0x4407f0). A script stops for the
frame on reaching a command with flag 2, before running it (0x44077b):
how that goes on is in [gle.md](gle.md#how-a-script-runs).

## In Reluva

Nothing reads the format yet.

## Sources and checks

- **Where the facts come from:** the file's bytes; the code that binds
  the commands' handlers and runs the scripts, read with `reluva-tool
  pe-disasm`.
- **How it was checked:** the file read to its end, 122 entries of
  0xac bytes after its header exactly; the commands' answers and
  branches in it match what the second mission's scripts did.

## Open questions

- The header's first two words, and the bytes from 0xa7 in each
  command.

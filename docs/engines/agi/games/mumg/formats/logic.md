# Mixed-Up Mother Goose: scripts (logics)

> **Status:** partial · **Code:** `src/engines/agi/formats/logic.cpp` · **Checked on:** the English DOS release, all 73 scripts · **Confidence:** confirmed unless marked

## Overview

A logic is a script: its code, and the messages the code shows or gives the
interpreter. All the game's rules are in its 73 logics. Logic 0 is the main
script. They are resources of the volumes
([resources.md](resources.md)), listed in `logdir`.

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The code's size, *n* |
| 2 | *n* | The code |
| 2 + *n* | 1 | The number of messages, *m* |
| 3 + *n* | 2 | Where the messages' text ends |
| 5 + *n* | 2 × *m* | Where each message starts, from message 1; 0 when there's none of that number |
| 5 + *n* + 2 × *m* | | The text: each message ends in a 0 byte |

The offsets in the last three rows count from 3 + *n* (`0x21ee`).

The text is scrambled: each byte is XORed with a byte of the key "Avis
Durgan", used over and over from the text's start (`0x7ab`, the key at
`0x8e9` in `agidata.ovl`). The offsets aren't.

## Behaviour

- The text is unscrambled as the script is loaded (`0x1243`)
  *(from the code)*.
- Logic 0 gives the interpreter its message 1, `MG`, as the game's name; the
  saved games are named with it, `MGSG.1`.

## In Reluva

`parseLogic` reads a script's code and messages. The code isn't run yet.
Detection reads logic 0's message 1, to know a release that isn't listed.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given: loading a
  script (`0x119a`) and finding a message (`0x21ee`); the files.
- **How it was checked:** in all 73 scripts the text ends where the script
  does; their 276 messages read as text; `agi.unit.logic`, on made-up
  scripts.

## Open questions

- The code's commands. The interpreter's tables of them are known
  ([PLAN.md](../PLAN.md#what-the-files-show)), but not yet written up here.

# Mixed-Up Mother Goose: scripts (logics)

> **Status:** decoded · **Code:** `src/engines/agi/formats/logic.cpp`, `src/engines/agi/formats/code.cpp` · **Checked on:** the English DOS release, all 73 scripts · **Confidence:** confirmed unless marked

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

### The code

One instruction after another. The first byte says what it is.

| Byte | Instruction |
|---|---|
| `00` | An action, `return`: the script ends (`0x2949`) |
| `01` to `FD` | Another action, then its arguments, a byte each ([commands.md](commands.md#actions)) |
| `FE` | Go to: 2 bytes, signed, how far on from the byte after them |
| `FF` | If: its tests, `FF`, then 2 bytes, how far to go on from the byte after them when it isn't true |

The interpreter has no action above 173; one ends the program with an error
(`0x2c4`) *(from the code)*.

### The tests of an if

All must be true. Each is a byte, then its arguments
([commands.md](commands.md#tests)). Two bytes that aren't tests can come
between them (`0x296c`):

| Byte | Meaning |
|---|---|
| `FC` | The start of an "or", and again its end: one of the tests between is enough |
| `FD` | The next test is the other way round: true when it's false |

`said` alone has arguments of no fixed number: a byte with how many words,
then each word's group in 2 bytes ([words.md](words.md)).

## Behaviour

- The text is unscrambled as the script is loaded (`0x1243`)
  *(from the code)*.
- Logic 0 gives the interpreter its message 1, `MG`, as the game's name; the
  saved games are named with it, `MGSG.1`.

## In Reluva

- `parseLogic` reads a script's code and messages, and `parseCode` the
  code's instructions. The code isn't run yet: that is phase 4 of
  [the plan](../PLAN.md#phases).
- `reluva-tool agi logic` prints a script's code, with the messages in their
  places.
- Detection reads logic 0's message 1, to know a release that isn't listed.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given: loading a
  script (`0x119a`), finding a message (`0x21ee`) and running the code
  (`0x293a`); the files.
- **How it was checked:** in all 73 scripts the text ends where the script
  does, and their 276 messages read as text. Their code was read to its last
  byte, 11,047 instructions, with every go to and if leading to where an
  instruction starts. `agi.unit.logic` and `agi.unit.code`, on made-up
  scripts.

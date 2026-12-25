# Mixed-Up Mother Goose: inventory (`object`)

> **Status:** decoded · **Code:** `src/engines/agi/formats/objects.cpp` · **Checked on:** the English DOS release, its one file · **Confidence:** confirmed unless marked

## Overview

`object` lists what the player can carry, with the room each thing is in at
the start. This game doesn't use it: its file has 8 bytes and one item,
named `?`. What a child carries is kept in the scripts' own variables
*(inferred)*. The file also says how many figures can be on the screen.

## Layout

The whole file is scrambled as the scripts' messages are
([logic.md](logic.md#layout)), from its first byte (`0xfa5`). Unscrambled,
with numbers little-endian:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The size of the table of items |
| 2 | 1 | The highest number a figure on the screen can have: 90 here, so 91 with the player's, number 0 (`0x1001`) |
| 3 | 3 each | The table |
| | | The names, each ending in a 0 byte |

### An item

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Where its name is, from the table's start |
| 2 | 1 | The room it is in; 255 when the player has it (`0x8ad`) |

## In Reluva

`parseObjects` reads the file, and `parseItems` the same list where it isn't
scrambled, in a saved game ([save.md](save.md)). `reluva-tool agi objects`
lists the items.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given; the file.
- **How it was checked:** the file was read to its last byte. With one item,
  it says little about longer lists: `agi.unit.words_objects` reads one with
  two, made up.

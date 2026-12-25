# Mixed-Up Mother Goose: directories and volumes (`logdir`, `picdir`, `viewdir`, `snddir`, `vol.0`-`vol.2`)

> **Status:** decoded · **Code:** `src/engines/agi/formats/resources.cpp` · **Checked on:** the English DOS release, all 7 files · **Confidence:** confirmed unless marked

## Overview

The game's scripts (logics), pictures, views and sounds are its resources,
each known by its kind and a number. They are kept one after another in
three volumes. Four directories, one for each kind, say where each is.

| Directory | Kind | Entries | Resources |
|---|---|---|---|
| `logdir` | logic | 202 | 73 |
| `picdir` | picture | 201 | 49 |
| `viewdir` | view | 201 | 100 |
| `snddir` | sound | 66 | 53 |

## Layout

### A directory

One entry of 3 bytes for each number, from 0. The file's size says how many
there are.

| Offset | Size | Field |
|---|---|---|
| 0 | high 4 bits | The volume; 15 when there's no resource of this number (`0x434c`) |
| 0 | low 4 bits | The offset's bits 16-19 |
| 1 | 1 | The offset's bits 8-15 |
| 2 | 1 | The offset's bits 0-7 |

The offset is from the volume's start (`0x2ebe`). Every entry without a
resource is `FF FF FF` in this release.

### A volume

Resources, each with a header, at the offsets the directories give.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | `12 34` |
| 2 | 1 | The volume's number, as in its name |
| 3 | 2 | The size of the data, little-endian |
| 5 | | The data |

## Behaviour

- The interpreter opens `vol.0` to `vol.4`, those that are there, and keeps
  them open (`0x307e`) *(from the code)*.
- Where a volume isn't there, it asks for its disk and tries again
  (`0x2e9c`, `0x2fef`) *(from the code)*.
- It checks a header's first three bytes (`0x2f38`). Where they're wrong, it
  says so, asks for the disk, and tries again or lets the player quit
  (`0x3039`) *(from the code)*.
- A script that asks for a resource its directory doesn't have gets a
  message, "not found" with the kind and number (`0x443f`)
  *(from the code)*.

## In Reluva

- `Resources` (`src/engines/agi/formats/resources.h`) reads the directories
  and the volumes they name into memory.
- `reluva-tool agi resources` lists every resource, and checks each.
- *Verify Game Files* compares each file with the listed release's MD5. For
  a release that isn't listed, it checks that each resource has its header
  and is whole, and names the volume where one isn't.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given: the
  directories' reader (`0x4303`) and a resource's (`0x2e54`); the files.
- **How it was checked:** all 275 resources were read, each with its header
  where its directory says and its data inside its volume;
  `agi.unit.resources`, on made-up files.

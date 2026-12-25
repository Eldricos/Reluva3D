# Avoid the Noid: tables in the program (`NOID.EXE`)

> **Status:** decoded · **Code:** `src/engines/noid/formats/program.cpp` · **Checked on:** version 1.1 · **Confidence:** from the code unless marked

## Overview

What stands on each floor, how everything moves and the speaker's tunes are
tables in the program itself. Reluva reads them from the player's copy.
Their places are version 1.1's (106,292 bytes, CRC-32 `25383b9b`); any
other program is refused.

The building is 12 screens: the street (0), ten of three storeys each (1 to
10, for floors 1 to 30) and the roof (11). A storey is 1 to 3, from the
bottom.

## Layout

Offsets are in the data segment, which starts `0x12b10` into the file.
Numbers are words, little-endian, unless it says bytes.

| Offset | What | Rows |
|---|---|---|
| `0x0094` | Where each storey's sprites are drawn, from the top of the screen | One not used, then storeys 1 to 3 |
| `0x03d0` | The most Noids there can be at once | A screen each |
| `0x03e8` | Where Noids come in: screen, storey, side (-1 from the left, 1 from the right), kind, chance (one frame in this many), speed (pixels a frame) | To screen 0 |
| `0x0a0a` | Trap doors: 14 screens, then 14 storeys, then 14 positions across | To screen 0 |
| `0x0b92` | Keys: 13 screens, 13 positions across, 13 down | To screen 0 |
| `0x0c1a` | Shut doors, in bytes: the left side's from the top storey, then the right side's; 1 is shut | Screens 0 to 10 |
| `0x0c5c` | Where doors are, from the top of the screen; they're drawn 5 pixels higher (`068b:0001`) | From the top storey |
| `0x0c62` | The player's animations | 25 of 40 bytes |
| `0x104a` | The Noids' animations | 25 of 40 bytes |
| `0x1432` | Furniture: screen, across, down, picture in `BACKGR.XYZ` | To screen -1 |
| `0x1488` | Phones: screen, storey, across, kind | To screen 0 |
| `0x57da` | The [speaker's tunes](sounds.md#the-speakers-tunes): a far pointer each | 13 |

The game copies a screen's rows to places with room for ten kinds of Noid,
ten pieces of furniture, three keys, four trap doors and four phones,
without counting them (`0258:0003`, `0969:0006`).

### Animations

A row's first byte is the sprite its steps count from, and each byte after
it a step, a frame long; both count from 1, and a step of 0 ends it
(`0069:13bc`). A row with nothing in it isn't used.

The even one of each pair faces right, the odd one left *(confirmed)*.

| Player's | What | Noids' | What |
|---|---|---|---|
| 0, 1 | Standing | 0, 1 | Standing |
| 2, 3 | Running | 4, 5 | Walking |
| 4, 5 | Walking | 6, 7 | Jumping |
| 6, 7 | Jumping | 10, 11 | Pouncing, and leaving on a spring |
| 8, 9 | Rolling | 12, 13 | Firing rockets both ways |
| 10, 11 | Knocked down | 14, 15 | A rocket |
| 12, 13 | Blown up | 16, 17 | Standing, with rockets |
| 14, 15 | Falling through a trap door | 18, 19 | Walking, with rockets |
| 16, 17 | Unlocking a door | 20, 21 | The plane |
| 18, 19 | Turning from it | 22 | A water balloon |
| 20, 21 | Hit by a water balloon | 23 | Its splash |

Which the program picks when was read for all of
[the player's](../systems/player.md#animations) and
[the Noids'](../systems/noids.md), and all were seen in play *(confirmed)*.

### Kinds

- **Noids:** 2 walks, 3 walks with a rocket launcher, 4 is a rocket by
  itself, 5 the plane, and 6 a water balloon, which no table has.
- **Phones** (used at `086a:0483`): 1 to 3 are the Noid's bomb, with that
  many rounds of laughs before it goes off; 4 a key; 5 a figure of the
  access code; 6 floor 29's computer; 7 the bonus; 8 floor 30's door, with
  its three locks. The computer and the door never ring (`086a:0423`). Once
  its key or bonus is taken, a phone becomes a bomb of one round.

## Behaviour

- **A frame** is two ticks of the PC's clock, 9.1 a second (`0069:000b`).
- **First drawn** (`0969:054b`): the floor's picture; every door, open ones
  too, on screens 1 to 10 (`068b:0001`); keys (`0601:0045`); furniture
  (`07a8:000e`). Phones are in the floor's picture already
  *(confirmed)*.
- **Doors** are drawn at 4 and 305 across.
- **The locked door** is on the left of floor 29. It flickers between two
  pictures until [the computer](../systems/building.md#floor-29s-computer)
  has the access code.
- **An open trap door** is a hole 28 pixels below the top of its storey
  (`04d2:000f`), and its front edge at 32, over whoever falls through
  (`04d2:02c5`).
- **A phone** is drawn a pixel above the top of its storey.

## In Reluva

- `noid::readProgram` reads them all, and fails if one makes no sense.
- `noid::drawFloor` draws a floor as it's first seen.
- The data viewer's Floors page marks what's where, and its Animations page
  plays every animation.

## Sources and checks

- **Where the facts come from:** the code that reads each table, at the
  addresses given.
- **How it was checked:** every picture the tables name exists. Every floor
  was compared with DOSBox's screen ([pictures.md](pictures.md)), which
  confirms the doors, keys and furniture. Films of the original in play
  confirm who comes in, the phones and the trap doors
  ([noids.md](../systems/noids.md#sources-and-checks),
  [building.md](../systems/building.md#sources-and-checks)).
- `noid.unit.program` tests the reader on tables made in code, and the
  `contents` step of `noid.gamedata` reads the game's.

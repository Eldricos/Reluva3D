# Parker Brothers Classic Card Games: the saved games (`Tom.rmy`)

> **Status:** partial · **Code:** `src/engines/hasbroclassic/formats/saves.cpp` · **Checked on:** a save of each of the nine games, made by the program in Reluva (December 2026) · **Confidence:** from the code unless marked

## Overview

One file for each player and game, in `saved games/`, named after the
player with the game's ending: `Tom.rmy` is Tom's Gin Rummy (0x55fde7).
Saving again writes over it. Only its first part is known here, what
every game shares, which is what Continue Game needs. What follows is the
game's own.

| Game | Number | Ending | The game's data, in bytes *(confirmed)* |
|---|---|---|---|
| Gin Rummy | 0 | `rmy` | 256 |
| Free Parking | 1 | `fpk` | 10,436 |
| Spades | 2 | `spd` | 6,968 |
| Rack-O | 3 | `hrt` | 756 |
| Hearts | 4 | `rak` | 496 |
| Rook | 5 | `rok` | 11,204; it depends on the variation |
| Cribbage | 6 | `crb` | 336 |
| Mille Bornes | 7 | `mbn` | 3,028; it depends on the cards held |
| Solitaire | 8 | `sol` | 1,706 |

Rack-O and Hearts have each other's ending: a slip in the program's table
(0x5afd68), with no harm done, as it saves and loads by the same one
*(confirmed)*. The table goes on with the board games' seven: `bkg`,
`chk`, `chs`, `cnt`, `dom`, `par` and `pnt`.

## Layout

The file is one gzip stream (RFC 1952), with no name or other extra
fields. Unpacked (written at 0x55fffb, read at 0x55fe5e):

| Offset | Size | Field |
|---|---|---|
| 0x00 | 2 | Version: 0x100 (0x5b0228) |
| 0x02 | 2 | The collection: 0 for the card games, 1 for the board games |
| 0x04 | 2 | The game's number |
| 0x06 | 4 | The size of the game's data |
| 0x0a | 0x88 | The table, below |
| 0x92 | | The game's data |

### The table

The program's own record of who is playing what (0x6f1ad8):

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 × 0x20 | The seats, below |
| 0x80 | 2 | How many are at the table, the computer's players among them |
| 0x82 | 2 | The game's number again |
| 0x84 | 2 | The variation, from 0 |
| 0x86 | 2 | The level, from 0 |

A seat:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 16 | The player's name, ended by a 0 if it's shorter |
| 0x14 | 1 | Their character |
| 0x15 | 1 | Their place at the table, from 1; 0 if they aren't at it *(inferred)* |
| 0x16 | 1 | 1 for a person, 2 for the computer *(inferred)* |
| 0x17 | 1 | 1 in every save seen |
| 0x1a | 1 | The seat's number, from 0 *(inferred)* |

The first seat's name is the one the file is named after *(confirmed)*.

## Behaviour

- **Saving** isn't allowed with more than one person at the table, nor in
  network play. Each game also says when it may be saved: mostly, when
  it's the player's turn
  ([running.md](../systems/running.md#when-a-game-may-be-saved-and-loaded)).
- **Loading** checks the version, the collection and the game against
  what's being played, and says so in a box if they don't match. Then the
  table and the game's data are taken as they are. Nothing in them is
  checked: a fourth variation of Rook, which has three, stops the program
  *(confirmed)*.

## In Reluva

- `readSavedGame` reads a file to the end of the table, once the gzip
  stream's checksum and the sizes agree. It refuses what no game could
  be.
- `savedGames` lists those in the save folder, then those an install
  brought along, for the launcher's *Continue Game* and *Saved Games*. A
  save whose player isn't in the list of players any more, or that isn't
  named after its player and game, is left out.
- The program itself loads the save
  ([running.md](../systems/running.md#continue-game)). Reluva writes none.

## Sources and checks

- **Where the facts come from:** the code at the addresses given, and the
  nine saves.
- **How it was checked:** the nine files read, their fields as they were
  set up; `hasbroclassic.unit.saves` on made-up files; the game-files
  test's `resume` steps, which make all nine and go on with each
  ([TESTING.md](../TESTING.md#the-game-files-test)).

## Open questions

- The games' own data.
- A seat's other bytes, which are 0 in every save seen.

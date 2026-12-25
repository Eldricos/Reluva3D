# Part 3's game program: an address map

A working note on `paga3.002`, version 1.02, unpacked: 184,336 bytes, made of
compiled BASIC and a little C, as [Part 2's](part2-game-program.md) is.
Everything here is read from the code. The rules it adds up to are on the
[systems/](../systems/) pages.

## Modules

| Segment | What it is |
|---|---|
| `0000` | The first BASIC module: the game |
| `0bc7` | The second: procedures |
| `12e9` | The BASIC runtime |

## The first module's routines

| Address | What it does |
|---|---|
| `0045` | Reads `PAGA3.TMP`, the pictures, the rooms and the tables |
| `042c` | A new game |
| `046c` | A room's start: `063d` its cells, `092a` worms and devils, `0b48` one-way passages, `0b98` statues; `0c38` its colours come back |
| `0d74` | The main loop; from `1154` on, the rooms' events ([below](#the-rooms-events)) |
| `2b10` | Al dies |
| `2cd0` | Keys and joystick; `31a6` a life given up |
| `31c3` | A half step of Al |
| `359f` | What's in Al's way, from `3617` on; `38f7` a one-way passage, `409c` ooze, `419b` the sleeper |
| `490f` | The way out |
| `4a3b` | The creatures, each in turn: `4a6f` the passages come back, `4f48` a worm pushes |
| `5861` | A worm's tail; `5b48` one that can't move |
| `5ed3` | A shooter; `61f5` its shot |
| `6544` | Al pushed |
| `6930` | Sparkling statues |
| `6a3d` | Ooze |
| `9135` | On CGA, the background white and black by turns |
| `6bb2` | A boulder pushed |
| `6e27` | A statue pushed; `714e` it breaks |
| `72f9` | Ends a half step at once |
| `746e` | A life more |
| `7501` | The score: carrying from it on |
| `7614`, `768a`, `772a`, `78da` | The room's number, the lives, the bonus, the gems on the panel |
| `77d0` | A gem taken |
| `794f` to `7af6` | A digit, 0 to 9 |
| `7b2a` | Pause |
| `7cb0` | Codes |
| `7e90` | Counting points |
| `85e7` | To the ending |
| `88a1` | Takes the room away |
| `8a7a` | Al in a puff of dust |
| `8c27` | The panel |
| `8d36` | The open way out's next picture |
| `8e96` | Waits for the reader of a message |
| `8fd5`, `91fd` | To the other world, and back |
| `93c9` | The other world won |
| `967f`, `978d` | The curse strikes, and lets go |

### The rooms' events

| Rooms | Addresses |
|---|---|
| 1, 4, 5, 6 | `1154`, `1434`, `15c8`, `1827` |
| 8, 13 | `197d`, `1ac8` (its walls `1b33`) |
| 14, 15 | `1ce3` (its ooze `1e35`), `23b4` |
| 19, 20 | `24c4`, `2537` (where its walls go `2568`) |

## The second module's procedures

| Address | What it does |
|---|---|
| `0100` | The menu, its questions, saving and loading, and the entry of a code |
| `1ecc` | A wait, or a sound by its number; `20cc` and `21ce` the two of magic |
| `243a` | Draws a cell by its number |
| `430d` | A box with a frame |
| `4e0b` | Writes a text in the game's letters |

## Variables

What's saved, from `3618` on, is in the table on
[saved games](../formats/saves.md#a-saved-game): word *n* is at `3618 + 2n`. The
rest that matter:

| Address | What it holds |
|---|---|
| `41b6` | The rooms, as the file has them |
| `746e`, `7470` | Not to be killed; points doubled |
| `7474` | The creature whose turn it is |
| `7476`, `7478` | How the shooters' picture changes, and which it is |
| `747e` | Passes since room 20's walls last moved |
| `7480` | The way a worm has just pushed Al |
| `7606`, `7608` | Whether a code was typed, and which |

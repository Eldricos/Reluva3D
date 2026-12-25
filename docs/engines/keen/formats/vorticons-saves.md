# Commander Keen: episodes 1 to 3's saved games, scores and settings (`SAVED?`, `SCORES`, `CTLPANEL`)

> **Status:** decoded · **Code:** `src/engines/keen/vorticons/progress.cpp`, `scores.cpp`, `saves.cpp` · **Checked on:** files written by the original · **Confidence:** confirmed unless marked

## Overview

What episodes 1 to 3 write beside their files, all in the same form, with a
place for what only one of them uses. A game is only saved on the map, so a
saved one is short: what Keen has, which levels are done, and where he stands.

## Layout

Numbers are little-endian; a word is 16 bits, and one that's a yes or no is 1
or 0.

### Saved games

`SAVED1` to `SAVED9`, 92 bytes, the program's own memory as it is (data
`0xaa94` in episode 1):

| Bytes | What |
|---|---|
| 0–1 | part 1 of episode 1's ship |
| 2–3 | part 3 |
| 4–5 | part 4 |
| 6–7 | the pogo stick |
| 8–9 | part 2 |
| 10–17 | the four keys, always 0 on the map unless by the cheat |
| 18–49 | levels 1 to 16 done |
| 50–51 | Keens left |
| 52–53 | shots |
| 54–57 | score |
| 58–65 | Keen's place on the map, across and down, in 4,096ths of a tile |
| 66–73 | the view's |
| 74–89 | whether each of episode 2's [eight cities](../games/keen2/systems/weapons.md#the-cities) is saved |
| 90–91 | always 0: nothing sets it *(from the code)* |

### Scores

`SCORES`, 204 bytes in episodes 1 and 2 and 203 in 3, seven of each, the best
first (data `0xaafe` in episode 1):

| Bytes | What |
|---|---|
| 0–27 | the scores, 32 bits each |
| 28–41 | whether part 1 was found, a word for each score |
| 42–55 | part 2 |
| 56–69 | part 4 |
| 70–83 | part 3 |
| 84–97 | how many of episode 2's cities were saved |
| 98–111 | the saved game's bytes 90–91, so always 0 *(from the code)* |
| 112–202 | the names, 13 bytes each: up to 12 letters, then a 0 |
| 203 | 0; not in episode 3 |

Without the file every score is 100, with three names in turn from the program.

### Settings

`CTLPANEL`, 44 bytes:

| Bytes | What |
|---|---|
| 0–1 | whether there's sound |
| 2–33 | keyboard or joystick, and where a joystick's middle ends |
| 34–43 | ten keys, by their scan codes: the eight directions, clockwise from up, then jump and pogo |

## In Reluva

- **The files** are written to Reluva's folder for the game, never the game's own. One
  that isn't there is looked for beside the game, so the original's are found,
  and either program reads the other's.
- The launcher's *Continue Game* lists `SAVED1` to `SAVED9`.
- **Scores** are read from 203 or 204 bytes, and written as 204 in every
  episode. Episode 3's program reads a file of any length, and never looks at
  that last byte *(from the code)*. A file of another length counts as none.
- **What follows a name's end** is 0. The original leaves the end of a longer
  name that was there before, which nothing shows.
- **A joystick's numbers** are written as the original has them before one is
  set up.

## Sources and checks

- **Where the facts come from:** the programs, and files they wrote in DOSBox.
- **How it was checked:** in episode 1, two games saved in both programs at the
  same place gave the same files, byte for byte, and so did one in each of 2
  and 3. Reluva goes on from the original's. Unit tests hold the layouts.

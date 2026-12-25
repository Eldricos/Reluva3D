# Paganitzu: the ending

> **Status:** partial · **Code:** `src/engines/paganitzu/part1/ending.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Part 1's ending follows room 20: Al and what he has found, in still pictures
and one scene that moves, with the text typed out as it's told. It takes nearly
five minutes, and no key shortens it. Addresses are in 1.01's `paga1.001`,
segment `0755`; messages are given by their
[numbers](../formats/messages.md).

## How it works

### The order

At `0755:018e`:

| Part | Picture | Messages, and how long each stays |
|---|---|---|
| 1 | `AL_NORM` | 126, 8 seconds |
| 2 | `PILLAR1` | 129, 8 |
| 3 | `AL_HAPPY` | 131, 9, taken away; 136, 9, taken away; 143, 4; then lightning |
| 4 | `AL_NORM` | 145, 146 and 148, 2 each, with lightning between and after |
| 5 | `PILLAR2` | The sphere rises (`0d11`): 149 and 152 |
| 6 | | The pillar sinks and the sphere comes nearer (`0f46`) |
| 7 | `AL_DUMB`, beside it | The sphere speaks (`10e1`): 154, 165, 172, 173, 185 |
| 8 | `AL_HURT` | 188 with lightning, then 189; and the sphere fades (`1576`) |
| 9 | `AL_POOR` | 200, 10 |
| 10 | `AL_MAD` | 205, 10; lightning, and 2 seconds more |
| 11 | A box | 211, 9; 216, 9; then 223, which asks whether to see it all again |

The screen fades out and in between the pictures, as on
[the title](title.md#how-pictures-appear).

**Text** is typed (`0000:4a52`): a letter takes a tick, and a blank, a digit or
a sign none. Taking it away writes it again in black, as slowly.

**The question** (`1b32`) takes only Y and N. N goes on to the
[high scores](score-and-lives.md#the-high-scores).

### The sphere

Three pictures, `OMI1` to `OMI3`, one a move, as 1, 2, 3, 2. They start with 1,
and go on from the last when the ending is told again. Each move is one tick:

- **Over the pillar** (`1ca3`) it starts at 102, 35 with a speed of 1 down, to
  which 1 is added each time, until it's beyond 3 either way: then 1 is taken
  off. So it swings. Under it the pillar's top is lit, two rows of light blue
  that are wider the lower the sphere is.
- **How long it swings:** 20 moves before message 149, 50 with it and 40 with
  152; then 41 at a time until it's at 45 or above as they end.
- **As the pillar sinks,** a row a move for 34 rows, it rises a row a move to
  the top of the screen, and then goes right, 4 a move, to 174.
- **As it speaks** it stays, for 80 moves with each message, but 40 for 172, 30
  for 185 and 79 for 189.

**It glows** by its three colours, 2, 3 and 13, being shown bright and dark by
turns for as long as a move lasts, five times and four, as fast as the PC
manages (`20b5`). While a message is typed it stays as it was last. **Five
stars,** crosses of 5 x 5 pixels, stand around it at random between two moves
(`1bca`).

### Lightning

Two patterns of flashes, waits of a tick, and thunder (`2154`, `224e`). A flash
(`234b`) shows the background white while the speaker plays twenty notes of
0.05 tick, by turns 140 to 239 Hz and 350 to 449, drawn by lot. Thunder
(`2455`) is 150 such notes, 40 to 44 Hz and 100 to 199.

## In Reluva

`Ending` tells it, with `Scene` for the pictures and `Console` for the time, the
colours and the speaker.

- **Every move and letter is a tick here.** On DOSBox at 8,000 cycles the
  original falls 1 to 2% behind, as its drawing takes some of them.
- **The sphere** is dark for the first half of each move and bright for the
  second, and so bright while a message is typed.
- **Flashes and stars** stay for at least 17 ms, or a screen of today might
  never show them.
- **The question** also takes Esc as no, and a controller's buttons.

## Sources and checks

- **Where the facts come from:** `paga1.001` at the addresses above.
- **How it was checked:** the original's ending was filmed whole in DOSBox, and
  each picture in it that stays for a tick, 2,281 of them, looked for in
  Reluva's. All are there, the text's typing included; in the sphere's scene the
  stars are elsewhere, and it glows at other moments. See
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original).
- **The sounds** were only read. *(from the code)*

## Open questions

- Parts 2 and 3: this page is Part 1's. Part 3's ending is a program of its
  own. They come in phases 6 and 7 of [the plan](../PLAN.md#phases).

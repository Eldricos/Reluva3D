# Paganitzu: the ending, and Part 2's middle scene

> **Status:** partial · **Code:** `src/engines/paganitzu/part1/ending.cpp`, `src/engines/paganitzu/part2/ending.cpp`, `src/engines/paganitzu/part2/middle_scene.cpp`, `src/engines/paganitzu/part3/ending.cpp`, `src/engines/paganitzu/part3/battle.cpp`, `src/engines/paganitzu/ui/storyteller.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

A part's ending follows room 20: still pictures and scenes that move, with the
text typed out as it's told. Part 1's takes nearly five minutes and Part 2's a
little over three, and no key shortens either. Part 3's is a program of its own,
of about sixteen minutes. Part 2 has another such scene after room 10, of about
six minutes. Addresses are in 1.01's `paga1.001`, segment `0755`, Part 2's
`paga2.001`, segment `0746`, or Part 3's `paga3.018`; messages are given by
their [numbers](../formats/messages.md).

## How it works

### Part 1's order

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

### Part 1's sphere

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

Part 2 has the same flashes and thunder, in one pattern of its own
(`0746:415f`).

### Part 2's

At `0746:170c`.

| Part | Picture | Messages, and how many seconds each stays |
|---|---|---|
| 1 | `BLUEAL`, which slides in from the right | 557, 3; 559, 2 |
| 2 | `OMIDAG` | 561, 3; 564, 2; 565, 2 |
| 3 | `OMIALDAG` | 566, 3; 570, 2 |
| 4 | `BLUEOMI`, then `BLUEAL`, then `BLUEOMI` | 571, 583 and 590, 5 each |
| 5 | `ALAWE` | 596, 3; lightning, twice; 600, 2 |
| 6 | | The dagger leaves Al's hand (`26d4`), rises, turns over and hangs above him (`2cdb`): 601 as it rises, 604 as it bobs up and down |
| 7 | `BLUEDIE` | It falls, turns and strikes him, and he sinks (`2f39`) |
| 8 | `BLUEOMI` | 605 and 611, 5 each |
| 9 | `ALDEAD` | 614, 5 |
| 10 | A box | 618 and 623, then 630, which asks whether to see it all again |

A move of the dagger takes a tick, and one of its bobbing two. As it bobs, black
lines cross it: the program wipes above it with a slanted line, where a box was
meant *(inferred)* (`3b49`).

### Part 2's middle scene

At `0746:00c0`, after room 10. Esc leaves out what's left of it.

| Part | What's seen | Messages |
|---|---|---|
| 1 | Al's face, `ALTALKE`, slides in from the right | 616, 3 seconds |
| 2 | A skull with two fires, `SKULLE`, and Al's back, `ALSBACKE`, rising before it in five steps, in five colours; then the others come up (`06b4`) | 421, with lightning |
| 3 | The skull speaks, in a box at the top right | 422, 427, 433 |
| 4 | Al's face | 439, 441, 455, 457, 471, 473, 482, 484, 493 |
| 5 | The skull again | 496, 501, 507, 509, 516, 518, 524, 525, 530, 531 |
| 6 | Al's face, which then slides off to the right (`1212`) | 536, 538, 547 |
| 7 | The skull alone, then black | 550, 553, and 556 with lightning |

- **The skull's messages** stay for eight rounds of its fires, which burn in
  four pictures, two ticks each, in the order 1, 2, 3, 4, 3, 2 (`3ee0`): 96
  ticks.
- **Al's** stay for 3 to 5 seconds, while he blinks now and then (`3c9d`).

Then the program starts the game again, with the room, score and lives it was
given.

### Part 3's

In `paga3.018`, segment `0000`, and from the spirit on `08dd`.

| At | What's seen | Messages |
|---|---|---|
| `03de` | `EGASKSM`, the skull. Al's ghost walks in from the left | 322 to 335, typed |
| `0941` | `COSMO`: rings of blue that run outwards, 4 seconds | |
| `0b7a` | `PAGANITZ`, the pyramid. A white flash, and the ghost is there; Maria comes from the right | 338 |
| `109c` | `OMICLOSE`, her face | 339 to 346, typed; 349; then 353 on black, until a key |
| `144b` | `EXTHUT`, a hut | 362, 365, 367, 5 seconds each |
| `17b1` | `HUTINT2`, inside, with the ghost | 369 to 379, typed; two silences of 10 seconds, whose words blink |
| `1d44` | The ghost becomes a man, flickering for 2 seconds | 380 |
| `206c` | A strip of that picture, with pages of text above it | 383, 392, 404 and 414, 25 seconds each; 426 and 431, 10 |
| `2671` | `OMISHOW2` | 436 and 441, 10; 447, 12 |
| `2916` | `NIGHT`: a fire burns and a river sparkles | 453 to 493, typed |
| `3037` | The hut again, a white flash | 507, 509; then 497 on black, until a key |
| `34f2` | `SKARENA`, the last fight, with two fires: Al and Devasco come | 512 to 524 |
| `3d08` | The god comes, in Maria's body | 526 to 558 |
| `4098` | Al lifts the dagger, and lets it fall | 561, 564, 569 |
| `537f` | She struggles with the god: her face in a window, and a tear | |
| `08dd:1132` | She falls, and the god's spirit leaves her | 575, 577, 582 |
| `08dd:19e0` | A pit opens under Devasco, and draws the spirit in | 585, 588 |
| `08dd:2241` | It struggles, 50 moves, and rises again | 591 to 613 |
| `08dd:2783` | Devasco leaps at it, and both are gone | |
| `08dd:2a89` | Al, Maria and the skull | 615 to 684 |
| `08dd:35c9` | `SUNSET1` | 687 to 711 |
| `7ae0` in `paga3.001` | "The End", from `FINALSP`, and below it three pages, each until a key | 714, 724, 747 |

- **Text** is typed a letter a tick, and taken away alike. Where a picture is
  behind it, it comes at once, outlined.
- **A key** ends a wait in which nothing moves, but not the pages of the plans,
  nor anything in the fight.
- **People** are cut out with masks: the screen is OR'd with the mask, and then
  XOR'd with the picture, whose colours are opposites for that.
- **Its last pages** are shown by the title's program, which goes on to the
  [high scores](score-and-lives.md#the-high-scores).

### On CGA

- **Part 1's** is the same, with one step of light where EGA has several.
- **Part 2's** middle scene and ending are the same, but that Al doesn't blink,
  and his coat behind the skull is a black box.
- **Part 3's** is told otherwise (`0000:0036` in `paga3.018`): still pictures
  (`P3CGA`..., in `.009`) with messages 751 to 952, 17 seconds a page or until a
  key. "The End" follows, as on EGA, with `CGAEND`.

## In Reluva

Each part's `Ending` tells it, with `Battle` for Part 3's fight and `CgaEnding`
for what it has on CGA, and `MiddleScene` the other, on `Storyteller`, which has
the typing, the lightning and the question. `Scene` has the pictures and
`Console` the time, the colours and the speaker.

- **Every move and letter is a tick here.** On DOSBox at 8,000 cycles the
  original falls 1 to 2% behind, as its drawing takes some of them.
- **The sphere** is dark for the first half of each move and bright for the
  second, and so bright while a message is typed.
- **Flashes and stars** stay for at least 17 ms, or a screen of today might
  never show them.
- **Al blinks** in Part 2 with a chance of 1 in 6 a tick. The original's depends
  on the PC's speed, and that's near it on DOSBox at 8,000 cycles.
- **In Part 3** Maria's struggle moves every 30 ms, near the original's on
  DOSBox at 8,000 cycles, where it goes as fast as the PC can.
- **The question** also takes Esc as no, and a controller's buttons.

## Sources and checks

- **Where the facts come from:** `paga1.001`, `paga2.001` and `paga3.018` at the
  addresses above.
- **How it was checked:** Part 1's ending was filmed whole in DOSBox, and
  each picture in it that stays for a tick, 2,281 of them, looked for in
  Reluva's. All are there, the text's typing included; in the sphere's scene the
  stars are elsewhere, and it glows at other moments. See
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original).
- **Part 2's ending and middle scene** were filmed and compared alike: every
  picture that stays for a tick is in Reluva's, but for one in each, taken in
  the middle of a letter's drawing. See [Part 2's
  TESTING.md](../games/paganitzu2/TESTING.md#against-the-original).
- **Part 3's** was filmed whole, in two parts that share a minute, and compared
  alike: of 4,228 pictures that stay for a tick, 4,194 are in Reluva's. The
  others are three pages that a key cut short at another moment, steps in the
  middle of a change, and the two fires, whose flicker goes by the clock ([Part
  3's TESTING.md](../games/paganitzu3/TESTING.md#against-the-original)).
- **On CGA** each part's ending, and Part 2's middle scene, was filmed whole and
  compared alike. All that isn't in Reluva's is Part 1's stars, some letters
  half drawn, and one picture of Part 3's, taken after its end.
- **The sounds** were recorded in DOSBox, and their pitches and lengths compared
  with Reluva's. Lightning lasted 1.12 to 1.26 seconds there, and 1.10 to 1.15
  here: its waits are ticks of the clock. DOSBox's screen shows few of the
  shortest flashes, which Reluva shows for a frame each.

## Open questions

None.

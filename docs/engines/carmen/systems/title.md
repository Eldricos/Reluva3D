# Carmen Sandiego: the title and the credits

> **Status:** partial · **Code:** `src/engines/carmen/game/title.cpp`, `src/engines/carmen/game/animate.cpp` · **Checked against:** the original, version 1.1, in DOSBox · **Confidence:** confirmed unless marked

## Overview

The makers' three crowns, sparkling; the game's name among twinkling stars
in letters that grow and glow; and the credits going up the middle. It
goes round until the player presses a key or clicks. Then comes Acme's
building at night, and the [lift](lift.md).

## How it works

By 0000:05cd. All its pictures are in `CAR4.DAT`:

| Set | Bank | What |
|---|---|---|
| 50 | 1 | A crown, the makers' line, and four sizes of a sparkle |
| 30 | 5 | The first line of the name |
| 40 | the first free, 9 | Its large letters, in four sizes, and the credits, a shape 112 pixels wide and 334 high |
| 65 | 6 | The building |

### The crowns

- Three of them, at (32, 20), (192, 20) and (112, 60) (DS:1f6), over the
  makers' line in white at (38, 140).
- Each has a sparkle at one of its four gems (DS:202), drawn at random
  (0000:1142): four pictures, 12 ticks each, the second and third crown
  one and two pictures ahead of the first. Then each has another, until
  288 ticks have gone by.

### The stars

- 500 of them, strewn as the program starts and never again: every x and y
  is even, so no two are side by side.
- Each is in one of five states, whose colours are 6, 2, 15, 15 and 2
  (DS:11e): grey, dark grey, white, white and dark grey. All start white.
- **To twinkle,** four stars drawn at random go on to their next state
  (0000:0515). One that has something drawn over it is left alone.

### The name

- The [tune](sound.md#what-plays-when) starts as soon as the screen is
  there.
- The stars come up from black to white, a step of 63 every four ticks
  (0000:1594); then the three reds of the name's first line, up to 56, 40
  and 24, a step every four ticks.
- From there on every wait does the same (0000:04c2): four stars twinkle,
  the glow goes on by one, and four ticks go by. That's longer than some
  of the waits given below, which it draws out.
- **The large letters** grow through their four pictures, nine ticks each
  (12, as it comes out), by the
  [animation](../formats/program.md#animations) at DS:14bc.
- **The glow** is 26 colours at DS:154 *(from the code)* that run through
  14 of the letters' 16: colour 15 - i of the bank is the (i + step)th of
  them, for i from 1 to 14.
- **The copyright,** along the foot, comes up to red 32, a step every two
  ticks. Its © is a character of the font, 0x83, drawn apart at (10, 170).

### The credits

- In gold, from the foot of the screen up, between x 104 and 216 (DS:1ee):
  four pixels every seven ticks (eight, as it comes out), 534 in all.
- They're drawn over the name and the stars, which are there again after
  they've gone by.
- Then the stars go down to black, the tune comes to its end, and it starts
  again with the crowns.

### Acme's building

By 0000:01dc. A key or a click ends the title. The screen goes black, then
the building comes. After 144 ticks its line of text comes up over it
(0000:0c1a), in white with a black edge, and after 144 more, the hall.

## In Reluva

`Title` does it all, over and over, until the player does something;
`play` in `src/engines/carmen/game/game.cpp` has the building.

- **The seed** is a random number of 16 bits, where the original counts its
  timer.
- **The original draws 100 numbers before the stars,** which Reluva doesn't
  yet, so the same seed strews other stars. They're most likely for the
  joins between the places (031b:0096) *(inferred)*, which come with the
  cases.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above, and
  36 photographs of it in DOSBox, 1.4 seconds apart, through the title and
  into its second round.
- **How it was checked:** the photographs' stars gave the seed that strewed
  them, 23,608, and Reluva's title was played from there. Of the first
  round's 25 photographs, 24 are Reluva's screens but for the stars and
  the glow, and the other caught the first screen halfway through a pass.
- **The stars and the glow** were checked by counting: for 14 of the
  photographs, one whole number of steps from the start gives the state of
  each of 203 stars in the open and the glow's place in its colours as
  well. Before the credits, photographs are 25 steps apart, which is four
  ticks each. During them it's down to 14: the credits went up as fast as
  Reluva's, but drawing them left DOSBox, set to 3,000 cycles, less time
  to twinkle in.
- `carmen.gamedata.play` keeps three of its screens
  ([TESTING.md](../TESTING.md#the-game-files-test)).

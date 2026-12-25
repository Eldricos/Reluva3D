# Wheel of Fortune: the computer's players

> **Status:** done · **Checked against:** the running original, whole rounds to the tick, and the code · **Confidence:** confirmed unless marked

## Overview

They fill the seats without a person. They don't look at the puzzle to
choose letters, but know the answer when they solve, and never get it wrong.

## How it works

Random numbers are from the first to the last given, both included.

### Choosing what to do

`0x020c`. It takes the part of the puzzle's letters still hidden, as a whole
percentage, and a random number `r` from 0 to 100. The first of these that
holds:

1. No consonants left: solve.
2. More than 70% hidden: spin.
3. Less than 20% hidden: solve.
4. `r` over 80, over $500 this round, and less than 40% hidden: solve.
5. `r` over 30: spin.
6. `r` under 10: spin, and **not look at what's been called** for the letter.
7. `r` from 10 to 30: buy a vowel, if there's one left and $250 to pay;
   otherwise spin.

### Choosing a consonant

`0x0514`. The 21 consonants are in a fixed order in
[the program's data](../formats/menu-exe.md). It starts at a random place:
the first 7 if `r` was 30 or more, the next 7 if it was less. From there it
takes the first that hasn't been called, going round.

In case 6 it takes the one it starts at, called or not, and at once, without
the pause it makes before other letters. If it was called, the turn is lost: its
one kind of mistake.

### Choosing a vowel

`0x04bb`. The same, from a random place in an order of five.

### Solving

`0x0777`. It fills the hidden letters in one by one, 50 ticks apart, the first
after 114. Any sound still playing is stopped first.

### A free spin

`0x33b8`. Offered one after losing a turn, it uses it 51 times in 101.

### Pauses

It waits, so that people can follow: 16 ticks before it chooses and
again as it does, 64 before a letter, 128 before it solves, 100 before it takes a
free spin or doesn't. When it has solved a round, the end stands until 300
ticks have passed since the game last began to count.

## In Reluva

`src/engines/wof/game/computer.cpp`, as above, with one random number drawn
wherever the original draws one. The pauses are in `round_play.cpp`.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
- **How it was checked:** rounds with one and two of the computer's players in
  them were recorded from the running original, and Reluva's made the same
  choices, at the same ticks, from the same random numbers
  ([playing.md](playing.md#sources-and-checks)). The unit tests have what it does
  for each number it can draw.
- That exactly 20%, 40% or 70% hidden, or $500, falls on the side given is
  *(from the code)*: no recorded turn is known to have had one.

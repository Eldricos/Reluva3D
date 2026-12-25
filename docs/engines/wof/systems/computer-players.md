# Wheel of Fortune: the computer's players

> **Status:** not started · **Checked against:** two games seen in the running original, and the code · **Confidence:** from the code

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

In case 6 it takes the one it starts at, called or not. If it was, the turn
is lost: its one kind of mistake.

### Choosing a vowel

`0x04bb`. The same, from a random place in an order of five.

### Solving

`0x0777`. It fills the hidden letters in one by one, 50 ticks apart.

### A free spin

`0x33b8`. Offered one after losing a turn, it uses it 51 times in 101.

### Pauses

It waits, so that people can follow: 16 ticks before it chooses and
again as it does, 64 before a letter, 128 before it solves.

## In Reluva

Not done yet.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
- **How it was checked:** the computer's turns were seen in the running
  original. The percentages weren't counted there.

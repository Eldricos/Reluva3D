# Family Feud: Fast Money

> **Status:** done · **Code:** `src/engines/familyfeud/game/fast_money.h`, `src/engines/familyfeud/game/game.h` · **Checked against:** the original's own code, in whole games · **Confidence:** confirmed unless marked

## Overview

The last round, for the family with more points: two of its members answer
the same five questions, and 200 points between them win $10,000.

## How it works

### Who plays

Two different members, drawn by chance (`0x231f`). If the two numbers are
the same, the first to play is the next in the family's order instead.

**The computer's family never plays.** If it has won, it makes one of three
excuses, by chance, and the game is over (`0x27ef`).

### The answers

- Each question has 15 seconds of its own. When they've run out the answer
  is empty.
- The first member answers all five, and only then are they shown and
  scored. Then the second does.
- **The second member can't give the same answer.** It's asked for again, in
  the time that was left, if it counts as the same answer as the first's or
  is spelt the same, right or wrong. An empty one is always taken.

### Points

Each answer that's on the question's list scores its points, not doubled or
tripled (`0x29c1`). The two members' are added up.

An answer shows as the matcher leaves it, so a misspelt one that counted may
show respelt ([answers.md](answers.md#oddities)).

### What it's worth

In `0x5aca`. The family wins, in dollars, its points from the four rounds
and its points from Fast Money, and with 200 or more in Fast Money $10,000
on top. A returning champion's earlier winnings are added to that
([champions.md](champions.md)).

## In Reluva

- **`FastMoney`** draws the two members, takes their answers and shows
  them one by one. As in the original, an answer is matched again when it's
  shown, by then perhaps respelt.
- **`Game`** adds up what the family wins, and draws the computer's excuse.
- What's seen and heard of it is in [screens.md](screens.md) and
  [time-and-sound.md](time-and-sound.md).

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
- **How it was checked:** in whole games played by the original's own
  program, by a model of these rules and by Reluva
  ([how](../TESTING.md#against-the-originals-own-code)). In the running
  game, 663 points in the rounds and 251 in Fast Money won $10,914, and an
  answer given twice was asked for again.

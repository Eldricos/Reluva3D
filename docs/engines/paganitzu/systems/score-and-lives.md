# Paganitzu: score, lives and bonus

> **Status:** partial · **Code:** `src/engines/paganitzu/game/rules.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

The panel on the left shows the room, the score, the lives, the bonus and
the keys left. The game keeps each as digits, one to a number, and its rules
follow from that. Addresses are in Part 1's `paga1.002`, 1.01.

## How it works

### Points

| For | Points |
|---|---|
| A key | 10 |
| A gem | 50 |
| A spider trapped | 100 |
| The wig | 500 |
| An inscription | 500 |
| A room | 1,000 and the bonus left |
| Room 20 | 16,000 and the bonus left |

All but the last two are doubled by [a code](menu.md#codes).

The score has six digits. At 1,000,000 it goes back to 0 *(from the code)*.

### Lives

A game starts with 4. The panel shows those after the one
being played, so a death with 0 left ends the game.

**An extra life** comes as the thousands' digit turns to 5: at 5,000,
15,000, 25,000 and so on (`0000:63ce`). The program looks for a 0 there as
well, for 10,000 and 20,000, but at a moment when the digit is still 10, so
those give none. Lives also come from two
[inscriptions](room-events.md#inscriptions). There are at most 99.

### The bonus

It starts at 500 and loses 1 every third
[pass](game-loop.md#a-pass-and-its-two-halves), 12 ticks of the clock: about
1.5 a second. At 0 it stays there, and nothing else happens.

### Points for a room

At `0000:6fc3`. As Al leaves, the points are counted from one number down
and the score up, by 35 at a time while there are that many, then by 1.

For room 20 the program sets out to give 15,000 and the bonus. Taking the
first 35 from 15,000 borrows once too often from the thousands, so 1,000 more
are counted: 16,000.

## In Reluva

`Rules::addScore` and `Rules::countPoints`, with the score a number rather than
digits. Room 20's extra 1,000 are kept.

## Sources and checks

- **Where the facts come from:** `paga1.002` at the addresses above.
- **How it was checked:** each kind of points, scores across 5,000, 10,000
  and 990,000, and lives across 9 were tried from made-up saved games
  ([Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original)).
  Room 20 was left twice: from a score of 0 with 297 of the bonus left, for
  16,297, and from 1,000 with none, for 17,000.

## Open questions

- Parts 2 and 3: this page is Part 1's. They come in phases 6 and 7 of
  [the plan](../PLAN.md#phases).

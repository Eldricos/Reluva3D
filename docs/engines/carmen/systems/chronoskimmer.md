# Carmen Sandiego: the Chronoskimmer

> **Status:** partial · **Code:** `src/engines/carmen/game/chronoskimmer.cpp` · **Checked against:** the original, version 1.1, in DOSBox · **Confidence:** confirmed unless marked

## Overview

The game's main screen from the moment an agent signs in: a machine with a
view of the place the player is in at the left, and at the right a screen
that tells what's going on, over a clock and four buttons. This page has how
it opens. What it does comes with the cases.

## How it works

By 0560:0000. Its pictures are in `CAR4.DAT`:

| Set | Bank | What |
|---|---|---|
| 350 | 5 | The case; the works behind its lid; the lid; the screen |
| 300 | 8 | Its parts: buttons, their names as shapes, the clock's figures, the year's, a lamp lit and unlit |
| 67 | 6 | The view of San Francisco at night, where Acme is |

### Its parts

- **The place's name** is in black on a plate at the top left, of colour 1
  of set 300 (0560:0762), over its picture at (8, 32) (0560:267f).
- **The year** is four pictures at the top right (0560:0643). At Acme it's
  the computer's own, or 1990 if that's earlier *(from the code)*.
- **The hours left** are two figures (0560:0582), unlit until there's a
  case.
- **The buttons** (0560:06be) are Travel, Search, Data and Abort. The first
  three are one picture with a shape for each name, in black. Each has a
  small lamp: red for Abort, green for the others.

### Opening

1. It comes up closed, in [five passes](screen.md#changing-the-picture), and
   stays so for 36 ticks.
2. The lamps blink (0560:0ceb): four times, one of the four lamps is lit
   for 8 ticks, by chance but never the same twice running, with a beep of
   its own.
3. The lid slides up (0560:0836): 4 pixels every 6 ticks, 30 times, and
   back down by 2 at the end, with a click.
4. For 72 ticks the works can be seen.
5. The lamps blink again, and the screen slides up from below over the
   works (0560:0969): 2 pixels every 3 ticks, 61 times, and a click.

A click waits 6 ticks, sounds, and waits 18 more once it's over (0560:25e2).

## In Reluva

`Chronoskimmer` opens it. There are no cases yet: a message says so, and the
player is back in the lift, in the lobby.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above.
- **How it was checked:** photographs of the original closed, with its lid
  half way up, with its works showing, and once it's open are equal to
  Reluva's, pixel for pixel and colour for colour, but for the message on
  its screen, which comes with the cases.

## Open questions

- How a case starts and all the machine does, for phase 7 of the
  [plan](../PLAN.md).

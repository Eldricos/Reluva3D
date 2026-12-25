# Family Feud: time and sound

> **Status:** not started · **Code:** none yet · **Checked against:** the original's own code, for the waits and tunes · **Confidence:** confirmed unless marked

## Overview

The game keeps its own clock, which its waits, its seconds and its tunes go
by, whatever the PC's speed. Sound is the PC speaker's, one tune at a time.

## How it works

### The clock

The game sets the PC's timer to 64 ticks a second (`0x78ce`), and back to
its usual 18.2 (`0x795f`) while it reads or writes files. Each time it sets
it, the PC's count of ticks starts from 0. It does so as a round starts,
among others, as it reads the face-off's pictures then.

**A wait** is a number of sixteenths of a second, 4 ticks each (`0x786d`).
The credits before the title come before the clock is set, so their wait of
16 is 3.5 seconds rather than one.

### Waits

| When | Sixteenths |
|---|---|
| The credits; the title with sound, without it | 16 at 18.2 ticks; 178, 54 |
| Who faces off, before the face-off | 54 |
| After a ring; before the computer answers | 18; 18 |
| After an answer in the face-off | 45 |
| Before the computer answers in its turn | 30 |
| After the computer plays or passes; after a player does | 54; 9 |
| Whose turn it is, whose chance to steal, who takes over | 45 |
| "Used already" | 36 |
| After the pot is paid; for each covered answer; after them | 30; 45; 30 |
| Who plays first, and second, in Fast Money | 54 |
| After the five answers; after each one shown | 15; 54 |
| Between the two members; after the second's | 20; 25 |
| Name taken, from the list; typed | 45; 27 |
| Before the cursor shows; after a key that chooses families, a champion or another game | 4; 3 |

A family's moves have waits of their own: 4 to a picture, and 2 between
*(from the code)*.

### Tunes

A tune plays while the game goes on, and a new one takes its place
(`0x79ed`). Their notes and names are in
[menu-exe.md](../formats/menu-exe.md#tunes). Some are in the program more than
once, and each place plays its own copy.

| Tune | When |
|---|---|
| Title | The title |
| Key | A choice made with one key: families, champion or not, a move in the list, play or pass (the computer's too) |
| Face-Off | A ring |
| Ask | As a name or an answer is to be typed |
| Second | Each second on the clock, 0 among them |
| Top Answer, Answer | An answer opened, the first on the board or another; in the face-off too |
| Last Answer, the Top One; Last Answer | The same when it's the board's last, but not in the face-off |
| Wrong Answer | A wrong answer |
| Reveal | Each covered answer after a round; each answer shown in Fast Money |
| Theme | The computer's excuse, the total and the champions, until the next tune |

### Sound on and off

F1 turns it off and on, wherever the game waits for a key or an answer. In
the face-off, before the ring, it doesn't: against the computer it counts as
any other key ([rounds.md](rounds.md#the-face-off)). A tune under way plays
on, but for the one that goes with the total, and the one after the
champions: there F1 stops it, or starts it again.

`off` on the command line starts the game without sound.

## In Reluva

Not done yet: [PLAN.md](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
- **How it was checked:** in whole games played by the original's own
  program and a model of these rules, every wait and tune in its order
  ([how](../TESTING.md#against-the-originals-own-code)). The clock's 64
  ticks were timed in the running game.

# Family Feud: which questions are asked

> **Status:** done · **Code:** `src/engines/familyfeud/game/question_choice.h`, `src/engines/familyfeud/game/random.h` · **Checked against:** the original's own code · **Confidence:** confirmed unless marked

## Overview

A game takes one set of five questions for its rounds and one for Fast
Money ([ff.md](../formats/ff.md)). A set isn't asked again until all have
been, which `flags.ff` keeps ([flags-ff.md](../formats/flags-ff.md)).

## How it works

In `0x2dae`, for either kind: 46 files for the rounds, 30 for Fast Money.

### Choosing a set

1. A file's number is drawn, each as likely.
2. From the one after it, and round from the last to the first, the search
   goes on to the first file with a set that hasn't been asked. The file
   drawn comes last.
3. If that one has none either, every set of this kind is marked as not
   asked, and the file drawn is taken.
4. The file's first set is taken if it hasn't been asked, else its second.
   It's marked, and `flags.ff` written, at once: a game that's left counts
   as played.

If the file is missing, the next one there is is read instead, the same
half of it. The mark stays on the one that's missing.

### The first question

The rounds ask the first four of the set's five questions. **In one game in
three the fifth takes the first's place,** by another number drawn. It
shows its own answers and points.

Fast Money asks all five in their order.

### Marks left from an earlier game

Which answers are open is marked for each question's place in the set
(`0xde3a`). As a set is read, as many marks are cleared as each of its
questions has answers. A file's second set is read after its first, into the
same place, so it clears as many as the longer of the two.

**No marks are cleared as the fifth question takes the first's place.** If
it has more answers than were cleared there, its last ones may still be
marked open from the game before, though the board shows them covered. Such
an answer:

- is refused as used already, and never opens, not even after the round;
- keeps the board from filling, so the round goes on to the third strike;
- **hangs the game** if the computer is right when no other is left: it
  looks for a covered answer for ever (`0x20de`).

It can't happen in the first game after the program starts.

### When

The rounds' set is chosen as a game starts, and Fast Money's after round 4,
whoever goes on to it.

### Random numbers

The program's own, from its C library (`0xbc73`):

```text
state = (state * 0xe5d + 3), in 16 bits
number from 0 to n - 1 = (state & 0x7fff) % n
```

**Nearly every number drawn starts from the clock** (`0x78c3`): the state is
set to the low 16 bits of the PC's count of ticks, then the number is drawn.
As the first number after that follows from the tick alone, what the
computer does follows from when it does it.

| Drawn | From the clock | Numbers |
|---|---|---|
| The file | yes | 46, or 30 |
| Whether the fifth question comes first | yes | 3 |
| The computer's name | yes | 5 |
| When the computer rings | yes | 5 |
| Whether the computer is right | yes | 5: right on 0, 1 and 2 |
| Which answer it gives | yes, again | the number of answers |
| Whether it plays or passes | yes | 5: it passes on 0, 1 and 2 |
| Who's first in Fast Money, then who's second | yes, once for both | 5 |
| The computer's excuse | no: it goes on from the last | 3 |

The game sets the count to 0 whenever it starts its own clock
([time-and-sound.md](time-and-sound.md#the-clock)), which it does before
each round.

## In Reluva

- **`drawQuestions()`** chooses a set and marks it.
- **`Random`** is the original's random numbers. It's given its clock, so
  that a test can say what's drawn.
- **Every answer starts covered:** marks left from an earlier game aren't
  kept ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#bugs-fixed)).
- **A question file that can't be read** is passed over like a missing one.
- **`RecordFiles`** writes `flags.ff` as a set is chosen, in the player's
  saves ([champions.md](champions.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
- **How it was checked:** in whole games played by the original's own
  program, by a model of these rules and by Reluva, with `flags.ff` new, partly used, used
  up, cut short and missing, and with question files missing. The marks left
  from an earlier game were found so: the model did the same up to the hang
  ([how](../TESTING.md#against-the-originals-own-code)).

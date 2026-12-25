# Carmen Sandiego: a career

> **Status:** done · **Code:** `src/engines/carmen/game/career.cpp`, `src/engines/carmen/game/agency.cpp` · **Checked against:** a run of the original, version 1.1, in DOSBox, with a case won at each rank · **Confidence:** confirmed unless marked

## Overview

An agent starts at the lowest of seven ranks and goes up as they solve
cases. Each new rank but the last comes after a test: a word to look up in
the encyclopedia the game was sold with. For the last, they catch the gang's
leader, and go into the Hall of Fame. After 80 cases they retire, and are on
the roster no more.

## How it works

By 0166:07f0, once the Chief has said what became of the thief. One is added
to the agent's cases, and then it's the first of these that's true:

| When | What comes of it |
|---|---|
| The thief was the leader | The rank goes up, and the agent's name into the [Hall of Fame](../formats/saves.md#the-hall-of-fame), in place of its first name if there are 24. Four texts |
| They've solved 80 cases | They're struck off the roster and signed out. Two texts, and the machine goes home without asking about another case |
| They've solved as many as [their rank takes](#the-ranks) | [The test](#the-test); then the rank goes up, with a letter |
| Anything else | A word that it goes on their record; at the highest rank, for each tenth case, a commendation |

The roster is written before any of these texts, and after the test.

### The ranks

A rank ends once this many cases have been solved in all
([program.md](../formats/program.md#the-ranks)):

| Rank | 0 | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|---|
| Cases | 1 | 6 | 15 | 25 | 35 | 50 | 80 |
| Floor of their desk | 2 | 3 | 3 | 4 | 4 | 5 | 5 |

- **Rank 5** ends with the leader: an agent of that rank with 49 cases
  always gets them ([case.md](case.md#the-start)), and can by chance before
  that, which ends it as well *(from the code)*. If the leader
  gets away, the 50th case solved has the test, like any other rank's.
- **The first letter** is one of its own. All the others are the same but
  for the rank's name.
- **Ranks 1, 3 and 5** come with a desk on another floor, and two more
  texts about it.

### The test

By 0166:185a:

1. The Chief says there's one more test.
2. The question asks for the bold word at the top of a page of the
   encyclopedia: one of [24 pages](../formats/program.md#the-encyclopedias-pages),
   at random. Under it is a white line, from (206, 112) to (290, 126).
3. The answer is typed on it, from 4 pixels in: 12 characters at most, with
   Backspace. The lamps blink with their beeps after each.
4. It's right if it's the page's word of
   [text 9020](../formats/text.md#where-the-texts-are), whatever its
   capitals and with spaces around it. A wrong one has a beep, and the line
   is empty again.
5. After five wrong ones there's an alarm, with all four lamps lit, and the
   program ends. Nothing has been written, so the case doesn't count.

## In Reluva

`reward` has all of this, and `Agency` keeps the agent.

- **The test shows its answer,** in yellow under the line, unless *Show
  Encyclopedia Answers* is off in *Game Settings*. The word is read from
  the player's own `CAR4.DAT`. The question was put there against copying,
  and the book is seldom still with the game; with it, the option gives the
  test back as it was.
- `reluva-tool carmen career` plays an agent's whole career, each case
  solved, and says when each rank came.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above.
- **How it was checked:** eight cases were won in one run of the original,
  with the agent's rank and cases set in its memory before each: one for
  each letter, the leader's, a commendation and the retirement. The same was
  done in Reluva, from the same random number. The hours, the places and the
  random number were the same at all points where they were read, and 1,094
  of 1,154 photographs are equal to one of Reluva's screens, pixel for
  pixel, with the answer turned off. Of the other 60, 32 were taken while
  the original read the robot's pictures from its disk, with the panel empty
  already, and 28 while it was drawing.
- The rarer ends were done the same way in two more runs: five wrong
  answers, and a 50th case with a thief who isn't the leader. No hours,
  places or random numbers differ, and 423 of 446 photographs are equal, up
  to the lit lamps of the alarm; the rest are of the same two kinds. The
  original's roster was as before the five answers.
- The Hall of Fame both wrote is the same, byte for byte, and so is the
  roster but for what's past its last agent
  ([saves.md](../formats/saves.md#in-reluva)).
- `carmen.unit.career` goes through every end above, and
  `carmen.gamedata.career` from the first rank to the retirement
  ([TESTING.md](../TESTING.md)).

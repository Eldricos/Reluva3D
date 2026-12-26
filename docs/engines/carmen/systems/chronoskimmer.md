# Carmen Sandiego: the Chronoskimmer

> **Status:** done · **Code:** `src/engines/carmen/game/chronoskimmer.cpp`, `src/engines/carmen/game/dashboard.cpp`, `src/engines/carmen/game/investigation.cpp`, `src/engines/carmen/game/search.cpp`, `src/engines/carmen/game/evidence.cpp`, `src/engines/carmen/game/capture_robot.cpp` · **Checked against:** the original, version 1.1, in DOSBox · **Confidence:** confirmed unless marked

## Overview

The game's main screen from the moment an agent signs in: a machine with a
view of the place the player is in at the left, and at the right a panel
that tells what's going on, with six small buttons beside it, over a clock
and four large buttons. This page has how it opens and works. What comes of
all that is by the rules of [a case](case.md).

## How it works

By 0560:0000. Its pictures are in `CAR4.DAT`:

| Set | Bank | What |
|---|---|---|
| 350 | 5 | The case; the works behind its lid; the lid; the screen |
| 300 | 8 | Its parts: buttons, their names as shapes, the clock's figures, the year's, a lamp lit and unlit, the chart |
| 67 | 6 | The view of San Francisco at night, where Acme is |

A place's picture is in bank 1 or 2, in turns, so that two can be seen at
once.

### Its parts

- **The place's name** is in black on a plate at the top left, of colour 1
  of set 300 (0560:0762), over its picture at (8, 32) (0560:267f).
- **The year** is four pictures at the top right (0560:0643). At Acme it's
  the computer's own, or 1990 if that's earlier *(confirmed)*.
- **The hours left** are two figures (0560:0582), unlit until there's a
  case.
- **The large buttons** (0560:06be) are Travel, Search, Data and Abort. The
  first three are one picture with a shape for each name, in black. Each has
  a small lamp: red for Abort, green for the others.
- **Four round lamps** over them blink before most of what the panel says
  (0560:0ceb): four times, one is lit for 8 ticks, by chance but never the
  same twice running.
- **The panel** is from (190, 30) to (305, 138), its text white.
- **The small buttons** are at its left: five from the top, 16 rows
  apart, and one at the bottom, which goes back or on. What each does is
  beside it, in yellow after an arrow (0560:2608). Those without words do
  nothing.

### Opening

1. It comes up closed, in [five passes](screen.md#changing-the-picture), and
   stays so for 36 ticks.
2. The lamps blink, each with a beep of its own.
3. The lid slides up (0560:0836): 4 pixels every 6 ticks, 30 times, and
   back down by 2 at the end, with a click.
4. For 72 ticks the works can be seen.
5. The lamps blink again, and the screen slides up from below over the
   works (0560:0969): 2 pixels every 3 ticks, 61 times, and a click.
6. The first time in a run of the game, it checks itself (0560:11f1): the
   lamps blink three times with their beeps, and it has three things to
   say, each for 216 ticks.

A click waits 6 ticks, sounds, and waits 18 more once it's over (0560:25e2).

### Pressing a button

- **The mouse** can press any button at any time, but one there's no choice
  of does nothing. **The arrow keys** go only between those there's a
  choice of: the large ones, or once one of these is pressed, the small ones
  (0560:26c0). Esc goes back, like the bottom button.
- **A small one** is down for 12 ticks, with a sound that starts again as it
  comes up (0560:0bc3). **A large one** too, and its lamp stays lit, with the
  others' out (0560:07c2).
- After a large one, the two round lamps nearest it blink, by turns
  (DS:2a10), with beeps. For Abort all four light four times at once, for
  12 ticks, with an alarm (0560:2303).
- From any of its menus the player can go straight to another large button's.

### The start of a case

The alert comes in four parts, each until the player goes on (0560:12f3). At
the last the hours run up from none, two ticks each, with a sound
(0560:259f). Then come three texts of 216 ticks each, and the trip to where
the theft was.

### A trip

By 0560:166a:

1. The year rolls through ten others at random, 6 ticks each, and stops
   (0560:05f8).
2. **On the case's first,** the panel says so for 72 ticks, and counts from
   five to one (0560:0dd5): figures of the game's font, each pixel 4 by 6,
   in red, 36 ticks each with a sound. **On any other,** it says so for 108
   ticks.
3. **The machine leaps** (0560:2072). After a first sound, the whole
   screen shakes (0560:239e): every 4 ticks it's 2 or 4 pixels to a side,
   and up to 4 up or down, at random. That's six steps, three times over,
   the last for no longer than its sound goes on. The second time the
   new view comes in, a sixth of its rows at each step, and then the
   country's name. A third sound ends it.
4. The hours it took are gone, and the panel has one of the place's three
   descriptions. It's there again whenever a menu is left.

### Travel

A chart slides down over the top of the view, 4 pixels every 4 ticks
(0560:1046), and back up once it's left (0560:10eb). It has a road for each
way there is, of which there are four at most, with the country's name: red
with a black shadow, from side to side as far as the place's era goes on
the scale below (0560:0ef7). The same names are beside the small buttons.

### Search

The menu has the witness, the informant and the scanner.

- **The scanner's ray** first moves over the view.
- **An accomplice** has the view for themselves, on black, for as long as
  they and their voice take. **A henchman** is over the view, with a tune.
- **What's said** is on the panel. If there's a second page, its label is
  red.
- **The object** is in a window over the view. The lamps blink once more
  before the text that names it (0166:0a4e).
  The fifth button gives a hint, twice.

### Data

- **The evidence computer** (0560:1b03) has an entry beside each of the five
  buttons, its value in red. An artist or an author stands alone, as what
  they are goes without saying. The bottom button computes: the lamps blink
  for 108 ticks without a beep, and after 72 more the answer comes.
- **A warrant** shows its text for 216 ticks. For the case's first, the
  Capture Robot is then put together in a window (0560:1ec0).
- **The dossiers** (0560:1a5c) are four pages of four suspects; the last
  button goes on to the next page. A suspect has their portrait in a window
  and two or three lines from text 9015 (02fb:0099). The leader's portrait
  is another for an agent of the highest rank *(confirmed)*.

### Abort

By 0560:04a8, it can save the case, get another, or end the program, which
it asks about first.

- **Saving** (0560:050d) blinks the lamps twice with their beeps, and says so
  for 144 ticks. Then the machine goes home. If the case can't be written,
  the panel says that, and it's back to the menu.
- **For another case** the machine leaps to a year from 0 to 2,500
  (0560:2169), where there's nothing in the view but a hundred stars, and
  the Chief has a word about wasting time.

### Going on with a saved case

By 0560:1272. An agent who has one is asked in place of the alert, with the
machine at Acme. For the saved one, the lamps blink twice. Then come four
texts: a word of welcome, as the hours run up; what was stolen; whom there's
a warrant for, or that there's none; and good wishes for the place, one of
three at random (text 9010). The trip there counts down like a case's first.
If the case can't be read, the panel says so, and the Chief has a new one.

### The end of a case

By 0166:04f7:

1. **If the thief's found,** nothing happens for 108 ticks, while the
   robot's pictures and sounds are read (0166:11cf). Then (0166:0b17) the
   view goes black, and they stand there. Three texts tell of the robot, 108 ticks each. The thief looks
   about and runs off to the left; the robot flies in from there, the thief
   runs back past it, and it follows. They stop, and it comes down over
   them. A ray grows down from it, a row every 2 ticks. Then come two more
   texts.
2. **The Chief's message** comes with a sound of 108 ticks, and then a tune.
3. **If the case is won,** the thief vanishes from the ray in a shaking of
   that part of the view, and the robot flies up and away (0166:104e). **If
   not,** it flies off, and the thief runs away. With no hours left there's
   only the message.
4. **What it does for the agent** comes next, if it's won: a new rank, or a
   word about it ([career.md](career.md)).
5. **The view is back,** and the Chief asks whether the player wants
   another case. If not, there are two more texts, and the machine goes
   home in a trip like any other.

## In Reluva

`Chronoskimmer` opens it, checks it, and has the agent work on cases.
`Dashboard` is the machine: its instruments, view, panel and buttons.
`Investigation` is a case on it, with `search`, `useEvidence`,
`readDossiers` and `CaptureRobot` for its parts, by the rules in
[`Case`](case.md).

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above.
- **How it was checked:** of nine runs of the original in DOSBox
  ([case.md](case.md#sources-and-checks)), 893 photographs were compared
  with Reluva's screens, played with the same presses. 795 are
  equal to one of them, pixel for pixel and colour for colour. Of the other
  98, 81 are of a promotion's question, which wasn't there yet and has been
  compared [since](career.md#sources-and-checks), and 17 were taken while the
  original was drawing: a menu half gone, a text half written, a lamp's last
  rows.
- **Its sounds** were the same, in the same order and at the same times
  ([sound.md](sound.md#sources-and-checks)).
- `carmen.unit.chronoskimmer` goes through every menu and every end, and
  `carmen.gamedata.case` through four cases
  ([TESTING.md](../TESTING.md)).

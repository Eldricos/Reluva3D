# Paganitzu: a room, from its start to its end

> **Status:** done · **Code:** `src/engines/paganitzu/game/part_rules.cpp`, `src/engines/paganitzu/ui/game.cpp`, `src/engines/paganitzu/ui/part_stage.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

A room starts, runs in steps of about a ninth of a second, and ends as Al leaves
it, dies or is given up. The puzzles rest on what moves when, so the order below
matters as much as the rules do. The parts go alike, but for what's told of
[Part 2](#part-2s-differences) and [Part 3](#part-3s-differences). Addresses are
in Part 1's `paga1.002`, 1.01, if not said otherwise; the numbers of things are
those of the [rooms](../formats/rooms.md#part-1s-things).

## How it works

### Starting a room

At `0000:04d2`, each time a room begins, whether new or again:

1. The bonus is set to 501 and one is taken off at once: 500. The keys to
   find, the lists below and the pads are cleared.
2. The old room is taken away, a cell at a time, in the opposite of the
   order a room appears in *(from the code)*.
3. The room's cells are copied from the [rooms file](../formats/rooms.md).
   Room 17 starts dark. If the wig lay somewhere, it's put back there (48).
4. The cells are gone through **in the order of the rooms file's table 21**,
   not from the top left. Each is drawn, and what's in it is noted: a key
   counts as one to find; gems, and water with the ends of its pipes, go in
   lists for show; spiders, spikes and snakes are numbered; the two pads
   of each pair are noted and taken out of the room.
5. The creatures take three half steps before Al is there to play.
6. Al appears in a puff of dust, looking right.

As the creatures' numbers come from table 21's order, so does which of them
moves first.

### A pass, and its two halves

The game (`0000:0b23`) goes round in passes, each of two halves:

| | First half | Second half |
|---|---|---|
| 1 | One more pass is counted for the bonus | |
| 2 | Keys are looked at, and Al moves | The same |
| 3 | The creatures move, in the order of their numbers | The same |
| 4 | A gem may sparkle | The same |
| 5 | Waits | Waits, while the water flows |
| 6 | | Every third pass, the bonus loses 1 |
| 7 | | The room's own [events](room-events.md) |

- **A half lasts 2 ticks** of the PC's clock (18.2 a second), 0.11 seconds:
  each waits until BASIC's `TIMER` has moved on by at least 0.06, and it
  moves by 0.055 at a time. A pass is 4 ticks, and the bonus falls every 12.
- **Al and a spider take two halves a cell,** the first for going over and
  the second for arriving. A snake looks once a half, and spears rise a cell
  a half. So a spear goes twice as fast as Al.
- **A key pressed** counts only while it's held as a half starts. Al can
  start in either half, and so be half a step out of time with the spiders.
- **The cells change as a step starts,** not as it ends: from then on, Al or
  the spider is in the new cell for every rule.
- **While the creatures move, Al's cell holds 67.** It holds 47 from the
  start of his step until then.

### Dying

At `0000:284a`. Al's state becomes 100 and he can't move, but the creatures
go on, a half step every 2 ticks, and so do the gems and the water. After a
snake's shot a half takes 1 tick instead, and smoke rises from what's left of
Al: each half his cell's picture moves a row up, with a grey pixel under it
(`0000:2691`). Then:

- Enter, Space or F6 starts the room again, with one
  life less. The score stays.
- With no life left, "Game over" shows for a while, or until a key, and the
  title comes back.

F6 does the same while Al lives, for when he's shut in.

### Leaving

Al walks into the open way out (100). The points for the room are counted
([Score](score-and-lives.md#points-for-a-room)) and the next one starts.
After room 20 the ending follows: the game writes `-KSEND` and the score to
`PAGA1.TMP`, and starts `paga1.001`.

### Gems and water

For show only; neither changes a rule. *(from the code)*

- **Gems sparkle** (`0000:3e76`) at random: gems of the room's
  list, drawn by lot.
- **Water** (`0000:418b`) shows its tile and the one after it by turns, two
  cells of the list each time it's called. It's called as often as the
  processor manages within the second half, so a faster PC has faster water.

### What is random

Three things, all drawn from BASIC's generator *(from the code)*: the gems'
sparkling, the wig falling off ([Al](al.md#the-wig)) and the drops where
spikes have caught Al. **No creature moves at random:** the same keys at the
same halves give the same room.

### Part 2's differences

In `paga2.002`: a room starts at `0000:0756`, a pass at `0000:1128`.

- **As a room starts,** no creature moves before Al is there.
- **Al's cell** holds 67 for a whole pass: nothing else marks his steps.
- **Amulets** come before the creatures in each half: the one that lies blinks
  or goes off ([Al](al.md#part-2s-amulets)).
- **Lava** flows once a pass, early in the second half (`0000:125c`), however
  fast the PC is, and stands still once Al's dead.
- **After Al's death** the creatures go on as in Part 1, at the same pace, and
  so do the room's events. He turns to ash first, which takes 1.7 seconds
  (`0000:3675`).
- **After room 10** comes a [scene](ending.md#part-2s-middle-scene): the game
  writes `-KSMID` with the room, the score and the lives, and starts the title's
  program, which starts the game again. So the codes in use end there.
- **After room 20** the [ending](ending.md#part-2s) follows, as in Part 1.
- **What is random:** the gems' sparkling, and what only shows. Nothing that
  changes a room.

### Part 3's differences

In `paga3.002`: a room starts at `0000:046c`, a pass at `0000:0d74`.

- **As a room starts,** no creature moves before Al is there. Balls are gone,
  and a [curse](al.md#the-curse) waits again.
- **The other world** comes and goes in a flash of all the colours (`8fd5`,
  `91fd`, `0c38`), and its room appears over the old one, which isn't taken away
  first (`0618`). So does room 20's second half.
- **After the creatures,** in each half, the open way out shows its next picture
  (`8d36`), and then the curse may strike or let go.
- **The ooze** flows once a pass, as Part 2's lava.
- **After Al's death** everything goes on as before, at the same pace, until
  Enter, Space or F6.
- **After room 20** the [ending](ending.md#part-3s) follows, a program of its
  own, `paga3.018`.
- **What is random:** the curse, where it puts Al, and the places of room 15's
  way out and room 20's walls. These change a room, so in those two the same
  keys don't always do. Each of the places is as likely as another: in DOSBox 83
  ways out and 464 walls were spread evenly.

## In Reluva

`PartRules` (`game/`), with each part's `Rules` (`part1/` to `part3/`), has the
rules, half step by half step, and knows nothing of time or the screen. It tells
a `Show` what happens as it does: each part's `Stage`, on `PartStage`
(`ui/part_stage.cpp`), draws and plays it. `Game` (`ui/game.cpp`) runs the
passes, waits between the halves and reads the keys.

- **A half** ends 2 ticks after the tick it began in, by the system's clock,
  however long its drawing took, as the original's does.
- **Part 1's water** moves 8 times in a second half. On DOSBox the original's
  moves as often as the cycles allow. Part 2's lava flows once, as the
  original's.
- **What the original does as fast as the PC manages** has a pace of its own
  here, close to the original's on DOSBox at 8,000 cycles, by a film of its
  screen:

| What | Here |
|---|---|
| The old room vanishing | 1.5 ms a cell |
| The new one appearing | 3 ms a cell |
| A box opening | 4 ms a step |
| Points being counted | 6 ms for each 35, or each 1 |
| Al carried up by a spear | 7 ms a cell |
| Room 15's water draining, in Part 1 | 22 ms, twice |

  Many of these are shorter than a screen's own frame. On a slow screen, or
  with a cap on the frame rate, several then go by between two pictures, so
  that the whole takes as long.

- **Chance:** the wig has a generator of its own, apart from the gems' and the
  drops', so what only shows never changes a game. What's random in Part 3's
  rules has one too, with a seed of its own for each game started.
- **After the last life, or *Quit*,** the [title](title.md) comes back, and
  after room 20 the [ending](ending.md), in the same program. So does Part 2's
  scene after room 10, and it ends the codes too.

## Sources and checks

- **Where the facts come from:** each part's `.002` at the addresses above.
- **How it was checked:** Part 1's rules were written as a small model, apart
  from the engine, and compared with the original's
  [saved games](../formats/saves.md), all 815 words of each: see
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original).
  Each of the 20 rooms was started in both and left to run for 10 to 15
  passes, with no difference but the water's place in its list. The length
  of a half was measured from how far the bonus had fallen, at three speeds
  of processor.
- **The two releases:** the code of 1.02's game is 1.01's, byte for byte
  but for addresses and one test: in the dark room, 1.02 doesn't draw a
  boulder as it's pushed.

- **Reluva** was compared with the same model over 9,600 random games, half of
  them in made-up rooms, and with the original's saved games and its screen: see
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original).
- **Part 2** was compared directly, 61 saved games of the original's with those
  the engine makes of the same keys, all 949 words of each: see
  [Part 2's TESTING.md](../games/paganitzu2/TESTING.md#against-the-original).
- **Part 3** was compared directly too, all 1,487 words of each saved game: see
  [Part 3's TESTING.md](../games/paganitzu3/TESTING.md#against-the-original).

## Open questions

None.

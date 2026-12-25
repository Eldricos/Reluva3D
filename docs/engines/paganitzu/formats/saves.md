# Paganitzu: saved games and high scores (`.SAV`, `.SCO`)

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/saves.cpp`, `src/engines/paganitzu/part1/saved_game.cpp`, `src/engines/paganitzu/part2/saved_game.cpp`, `src/engines/paganitzu/part3/saved_game.cpp` · **Checked on:** a player's seven saved games and three tables of scores · **Confidence:** confirmed unless marked

## Overview

A part keeps up to five saved games beside its files, `P1_GAME1.SAV` to
`P1_GAME5.SAV` for Part 1, and its best scores in `P1_HIGH.SCO`.

## Layout

### A saved game

[Saved memory](bsave.md) of the game's variables from `0x3618` on: 1,630
bytes in Part 1, 1,898 in Part 2 and 2,974 in Part 3. All three have these,
counted in words from the first:

| Word | Field |
|---|---|
| 1 | Al's cell, from 1; the saved room has 67 there |
| 2 | The way out's cell |
| 3 | The room's number |
| 7 to 12 | The score, a digit each, the ones first |

In the tables below, a list's first word is for its number 1, and
digits have the ones first.

### The rest of Part 1's

| Word | Field |
|---|---|
| 5 | How many creatures the room has |
| 14, 15 | The room's number again, in digits |
| 17 to 208 | The room's cells, as in the [rooms](rooms.md), as they were left |
| 209, 210 | The [wig](../systems/al.md#the-wig): the cell it lies in, or 0; and 0 before the curse, 1 worn, 2 lost |
| 245 to 259 | [Creatures](../systems/creatures.md), up to 15: each one's cell |
| 261 to 275 | A spider's side, as the step to it: 1, -1, 16 or -16 |
| 277 to 291 | The way a spider goes, likewise |
| 293 to 307 | A creature's kind: 0 none, 1 spider, 3 snake, 4 spikes |
| 309 to 323 | 1 for a spider half way through a step |
| 325 to 336 | 1 for spikes whose spear is rising |
| 338 to 349 | The cell a spear has come to |
| 351 on | The gems' cells, for their sparkle |
| 544 on | The cells of water and pipes' ends, for their flow |
| 736 | 1 while the room is dark |
| 738 to 740 | The bonus, in digits |
| 742, 743 | Keys left, in digits |
| 770 to 774 | Points being counted into the score, in digits |
| 776, 777 | Lives, in digits |
| 779 to 790 | The first [pad](../systems/al.md#pads) of each pair, 71's to 82's |
| 792 to 803 | The second |
| 804, 805 | How many gems and how many waters the lists have |
| 806 | The bonus, as a number |
| 807 | 0; 1 after a pad has moved Al, until he tries to move; 100 when he's dead |
| 808, 809 | The two places in the list of waters that were shown last |
| 810 | How far the room's [hints](../systems/room-events.md#hints) have come |
| 811 | 1 if Al looks right, 0 left |
| 812 | The step Al took last: 1, -1, 16 or -16 |
| 813 | How far the room's inscription has come |
| 814 | [Passes](../systems/game-loop.md#a-pass-and-its-two-halves) since the bonus last fell, 0 to 2 |

The program doesn't use words 0, 4, 211 to 243 and 744 to 768, nor the one
before each list, its number 0. *(from the code)*

### The rest of Part 2's

| Word | Field |
|---|---|
| 5 | How many creatures and burners the room has |
| 14, 15 | Lives, in digits |
| 17, 18 | The room's number again, in digits |
| 20 to 211 | The room's cells, as in the [rooms](rooms.md), as they were left |
| 246 to 260 | [Creatures](../systems/creatures.md#crawlers) and burners, up to 15: each one's cell |
| 262 to 276 | A creature's side, as the step to it: 1, -1, 16 or -16 |
| 278 to 292 | The way it goes, likewise |
| 294 to 308 | Its kind: 0 none, 1 crawler, 2 burner, 3 wraith, 5 a crawler that's shut in |
| 310 to 324 | 1 for one half way through a step |
| 326 on | The gems' cells, for their sparkle |
| 519 on | The lava's cells, for its flow |
| 712 to 714 | The bonus, in digits |
| 716, 717 | Keys left, in digits |
| 719 to 723 | Points being counted into the score, in digits: 0 in a saved game |
| 724, 725 | How many gems and how much lava the lists have |
| 726 | The bonus, as a number |
| 727 | 100 when Al's dead, else 0 |
| 728, 729 | The two places in the list of lava that were shown last |
| 730 to 733 | How far each of the room's [events](../systems/room-events.md#part-2s-levers) has come |
| 734 | 1 if Al looks right, 0 left |
| 735 | The step Al took last: 1, -1, 16 or -16 |
| 736 | 1 once the room's [hint](../systems/room-events.md#part-2s-hints) is found |
| 738 to 833 | Where each creature was drawn in the last three half steps, the oldest first: 16 words with how far right, then 16 with how far down |
| 834 to 881 | The last three cells each creature came to, the newest first, 16 words each |
| 898 to 907 | The ten levers on the ceiling: 1 up, 0 down |
| 909 to 918 | The ten burners in the floor: 1 lit |
| 920 to 929 | The levers on the floor |
| 931 to 940 | The burners in the ceiling |
| 941 to 944 | When Al put his amulet down, as BASIC's `TIMER` had it: a number of 8 bytes |
| 945 | The cell it lies in, or 0 |
| 946 | The [amulets](../systems/al.md#part-2s-amulets) Al carries |
| 947 | 1 once room 11's gems have turned to masks |
| 948 | [Passes](../systems/game-loop.md#a-pass-and-its-two-halves) since the bonus last fell, 0 to 2 |

The program doesn't use words 0, 4, 6, 13, 16, 19, 212 to 244 and 882 to
896, nor the one before each list. *(from the code)*

The file leaves out which of Al's amulets has a wraith in it, and the codes in
use. After loading, no amulet has one.

### The rest of Part 3's

Words 5 to 725 are as in [Part 2](#the-rest-of-part-2s), but for these:

| Word | Field |
|---|---|
| 294 to 308 | A creature's kind: 0 none, 1 worm, 2 shooter, 3 devil, 5 a worm that's shut in |
| 519 on | The ooze's cells, for its flow |
| 716, 717 | Gems left, in digits |

And after them:

| Word | Field |
|---|---|
| 726 | How many statues the room started with, but for empty ones |
| 727 | How many of them are [one-way passages](../systems/al.md#one-way-passages) |
| 728 | The bonus, as a number |
| 729 | 100 when Al's dead, else 0 |
| 730, 731 | The two places in the list of ooze that were shown last |
| 732 | How far the room's [events](../systems/room-events.md#part-3s-events) have come; 100 as room 20's second half starts |
| 733 | 1 if Al looks right, 0 left |
| 734 | The step Al took last: 1, -1, 16 or -16 |
| 736 to 831 | Where each creature was drawn in the last three half steps, as Part 2's 738 on |
| 832 to 879 | The last three cells each creature came to, the newest first, 16 words each |
| 880 to 1071 | The statues' cells |
| 1073 to 1264 | The passages' cells; 1 for one that's broken |
| 1266 to 1457 | The way each points: 1 up, 2 left, 3 down, 4 right |
| 1458 | The [other world](../systems/al.md#the-other-world): 0 no, 1 yes, 2 and 3 as a room starts after it, lost or won |
| 1459, 1460 | 1 if Al has a red ball, a blue one |
| 1461 | The [curse](../systems/al.md#the-curse): 0 none, 1 waiting, 2 and 3 struck, by turns |
| 1462 | The half steps it has lasted; before it, how often the sleeper was touched |
| 1465 to 1474 | [Room 20's](../systems/room-events.md#part-3s-last-room) moving walls: each one's cell |
| 1476 to 1485 | Where each was before |
| 1486 | [Passes](../systems/game-loop.md#a-pass-and-its-two-halves) since the bonus last fell, 0 to 2 |

The program doesn't use words 0, 4, 6, 13, 16, 19, 212 to 245, 718 to 723, 1463
and 1464, nor the one before each list. *(from the code)*

### High scores

Text: the five names, then the five scores, each on a line, the best first.
A score has a space on each side, as BASIC prints numbers.

## Behaviour

The original takes a saved game from another room if word 3 is changed, and
starts that room when asked to begin it again.

Part 1 checks nothing it loads: a saved game may hold any room, with anything in
it. It carries the digits of the score and the lives as it does in play, and
takes one off the bonus. Lists and places left over from another room stay until
something writes over them. Parts 2 and 3 do the same. An amulet that lay in the
room goes off at once, as its time is from another run of the program.

A saved game of Part 3's ordinary world, loaded while Al is in the other, is
drawn in the original with the other's tiles until the next room.

## In Reluva

Each part's `State::load` and `State::save` read and write its saved games,
every variable of them, so each of Reluva and the original loads the other's.
Reluva refuses a file of another length, or with Al or the way out outside the
room. Words the program doesn't use are written as 0, and so is the time of Part
2's amulet, which no loaded game can use.

A saved game of Part 3 always shows its own world's tiles.

`SaveSlots` has the menu's five places. Reluva writes in its own folder of
saves, never beside the game's files. A place empty there shows the original's
saved game of that number, if the game's folder has one, and can load it.

`readSavedGame` reads what the three parts share and the room's cells.
`readHighScores` and `writeHighScores` are for the scores, which `ScoreTable`
keeps in Reluva's own folder too; until it has some, the game's own are shown.
`reluva-tool paganitzu room` draws the room of a saved game and prints the
rest.

## Sources and checks

- **Where the facts come from:** each part's `.002`, where it saves, loads and
  starts a room; the files.
- **How it was checked:** in all seven saved games, word 1 is the only cell with
  67, and word 2 a way out. The scores of each part's first, `046128`, `050396`
  and `033959`, are what the original shows after loading it. About 70 saved
  games of Part 1 were then made up, loaded in the original, played for a moment
  and saved again; every word came out as [the rules](../systems/game-loop.md)
  say. The same was done with 61 of Part 2 and 70 of Part 3.
- **Reluva's own:** `paganitzu.unit.saved_games`, `paganitzu.unit.part2_rules`
  and `paganitzu.unit.part3_rules`, which also change every word of a file in
  turn, and the TESTING.md of [Part
  1](../games/paganitzu1/TESTING.md#against-the-original), [Part
  2](../games/paganitzu2/TESTING.md#against-the-original) and [Part
  3](../games/paganitzu3/TESTING.md#against-the-original).

## Open questions

None.

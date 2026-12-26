# Paganitzu: score, lives and high scores

> **Status:** done · **Code:** `src/engines/paganitzu/game/part_rules.cpp`, `src/engines/paganitzu/game/score_table.cpp`, `src/engines/paganitzu/ui/title.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

The panel on the left shows the room, the score, the lives, the bonus and the
keys left. The game keeps each as digits, one to a number, and its rules follow
from that. The five best scores are kept with their players' names. The parts
go by the same rules; Part 3's panel counts gems in place of keys, as they open
its way out. Addresses are in Part 1's `paga1.002`, 1.01, but where
`paga1.001` is named.

## How it works

### Points

| For | Part 1 | Part 2 | Part 3 |
|---|---|---|---|
| A key | 10 | 10 | |
| An amulet | | 20 | |
| A gem | 50 | 50 | 30 |
| A gem in the [other world](al.md#the-other-world) | | | 50 |
| A spider trapped | 100 | | |
| The wig | 500 | | |
| An inscription, or a [hint](room-events.md#part-2s-hints) | 500 | 500 | |
| A room | 1,000 and the bonus left | The same | The same |
| Room 20 | 16,000 and the bonus left | The same | The same |
| The other world won | | | 5,000 and the bonus left; 28,000 from room 20 |

All but those for rooms and the other world are doubled by [a
code](menu.md#codes). With it the other world gives 11,000, and from room 20
23,000.

The score has six digits. At 1,000,000 it goes back to 0.

### Lives

A game starts with 4, or 5 in Part 3. The panel shows those after the one
being played, so a death with 0 left ends the game.

**An extra life** comes as the thousands' digit turns to 5: at 5,000, 15,000,
25,000 and so on (`0000:63ce`). The program looks for a 0 there as well, for
10,000 and 20,000, but at a moment when the digit is still 10, so those give
none. Part 2 does the same (`0000:76e4` in `paga2.002`). Lives also come from
two of Part 1's [inscriptions](room-events.md#inscriptions), from Part 2's
masks, and three from winning Part 3's other world. There are at most 99.

### The bonus

It starts at 500 and loses 1 every third
[pass](game-loop.md#a-pass-and-its-two-halves), 12 ticks of the clock: about
1.5 a second. At 0 it stays there, and nothing else happens.

### Points for a room

At `0000:6fc3`. As Al leaves, the points are counted from one number down
and the score up, by 35 at a time while there are that many, then by 1.

For room 20 the program sets out to give 15,000 and the bonus, and gives 16,000.
As the count passes 10,000 it borrows wrongly: the thousands' digit becomes the
ten thousands' that are left and 10, where it should be 9 (`0000:71dc`,
`0000:95ee` in `paga2.002`, `0000:80ea` in `paga3.002`). A digit of 10 or more
isn't drawn, and leaves the 0 that was there: after 10,030 the box shows 995,
960 and so on down to 15, and then 9,980.

**Part 3's other world** (`0000:94a6`) gives 5,000, or 10,000 with the code.
From room 20 the ten thousands are 2, for 25,000 or 20,000. The count borrows in
the same way at 20,000, where it's 2,000 too many, and at 10,000. What comes of
it is in the table above.

The panel's room number stays that of the room just left until the next one
starts.

### The high scores

In `paga1.001`. The table is a [file](../formats/saves.md#high-scores) of five
names and scores. Without one the program writes its own (`0000:3f7d`): five
names it holds, with 5,555, 4,444, 3,333, 2,222 and 1,111. Parts 2 and 3 have
names of their own, with the same scores.

When a game ends, by *Quit*, the last life or the [ending](ending.md), its score
is taken if it's higher than the fifth (`0000:406a`). It goes below any equal to
it (`46be`). First the player types a name, beside a picture (Al's portrait, the
dagger in Part 2 or the skull in Part 3) and message 408, 121 in Part 2 or 179
in Part 3 (`437e`):

- Letters, small ones made capitals, the blank and `!`, `?`, `-`, `.` and `$`
  are taken, up to 15. Each of these keys beeps, 3000 and 4000 Hz, even once the
  name is full.
- Backspace takes the last away and beeps 2000 and 1000 Hz. Other keys do
  nothing.
- Enter ends it. A name may be empty.

The name is written in the letters the PC's screen has built in, with a dot for
each place that's left and a line at the next, shown and hidden for 4 ticks
each, on CGA as well. The [title](title.md#the-title) then opens on the table.

## In Reluva

`PartRules::addScore` and `PartRules::countPoints`, with the score a number
rather than digits. `PartRules::count` keeps the wrong borrowing, and what the
box shows meanwhile.

`ScoreTable` reads the table, from Reluva's own folder or else the game's, and
writes it in Reluva's own. `Title::enterScore` has the name typed:

- **The letters** are the game's own, not the PC's built-in ones.
- **A keyboard's own layout** decides what's typed. A controller's select button
  ends the name.
- **The first table** is written only once a score is taken.

## Sources and checks

- **Where the facts come from:** `paga1.002` and `paga1.001` at the addresses
  above, and those of Parts 2 and 3.
- **How it was checked:** each kind of points, scores across 5,000, 10,000 and
  990,000, and lives across 9 were tried from made-up saved games ([Part 1's
  TESTING.md](../games/paganitzu1/TESTING.md#against-the-original)). Room 20 was
  left twice: from a score of 0 with 297 of the bonus left, for 16,297, and from
  1,000 with none, for 17,000. In Part 2, gems, keys, an amulet and masks were
  taken, hints found, and a gem taken at 999,960 points and 9 lives ([Part 2's
  TESTING.md](../games/paganitzu2/TESTING.md#against-the-original)). In Part 3,
  gems and a room were counted, and the other world was won from an ordinary
  room and from room 20, with the code and without ([Part 3's
  TESTING.md](../games/paganitzu3/TESTING.md#against-the-original)). Room 20's
  way out was tried in Parts 2 and 3 as well, and a score going past 999,999 in
  all three. What the box shows as it counts was compared in films.
- **The high scores:** names were typed in the original, with small letters,
  digits, a blank and Backspace, and its file read. Its screen was filmed and
  Reluva's laid over it: but for the score itself, they differ only in the
  name's letters.

## Open questions

None.

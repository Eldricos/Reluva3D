# Mixed-Up Mother Goose: the rhymes

> **Status:** done · **Code:** the game's own scripts, run by `src/engines/agi/game/interpreter.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

Eighteen nursery rhymes each lack something: a thing, an animal or a
person. The child finds the twenty of them, lying or waiting in the wrong
places, and brings each where it belongs. The rhyme then plays, and with all
eighteen the game is won.

None of this is in Reluva's code. The rules are in the scripts, most of
them in logic 0, which this page is about.

## How it works

### What belongs where

A thing's number is what variable 31 is while the child has it, and its
view 30 more. Rooms 1 to 35 are Mother Goose Land, and 36 to 44 the insides
of its houses. A rhyme's script is the logic 50 above its room's.

| Thing | | Room | Rhyme |
|---|---|---|---|
| 11 | Peter's wife | 12, coming from room 19 | Peter, Peter, Pumpkin-Eater |
| 12 | Miss Muffet | 9 | Little Miss Muffet |
| 13 | The mouse | 41 | Hickory, dickory, dock |
| 14 | The three fiddlers | 37, after 22 and 23 | Old King Cole |
| 15 | The sheep | 23 | Little Bo Peep |
| 16 | The dog | 27 | Oh where has my little dog gone |
| 17 | The lamb | 13 | Mary had a little lamb |
| 18 | The fiddle | 7 | Hey, diddle, diddle |
| 19 | The pie | 43 | Little Jack Horner |
| 20 | The bread knife | 3 | Little Tommy Tucker |
| 21 | The plate of meat | 36 | Jack Sprat |
| 22 | The pipe | 37 | (King Cole wants it first) |
| 23 | The bowl | 37 | (and this second) |
| 24 | The broth | 21, coming from room 28 | There was an old woman who lived in a shoe |
| 25 | The candlestick | 33 | Jack be quick |
| 26 | The pail | 1 | Jack and Jill |
| 27 | The watering can | 31 | Mary, Mary, quite contrary |
| 28 | The sixpence | 15 | There was a crooked man |
| 29 | The ladder | 5 | Humpty Dumpty |
| 30 | The cockhorse | 18 | Ride a cockhorse to Banbury Cross |

### Where the things are at first

Variables 51 to 94 say what is in rooms 1 to 44. As a game starts, `random`
fills them:

- **The watering can** is always in room 34.
- **Rooms 1, 3, 4, 5, 7, 9, 10, 12, 13, 15, 18, 21, 23 to 27, 31 to 33, 38
  and 42** have nothing. Most are where a rhyme plays out of doors.
- **Two of the other outdoor rooms,** drawn first, have nothing either.
- **The other nineteen things** go one to a room in the nineteen rooms left,
  each drawn until the room is free. Things 11 to 17, which walk, aren't put
  in a house, nor 19, 21, 22, 23 and 30 where they belong. Some other rooms
  are barred too: 44 to thing 24, 40 to 28, and 11 to 30.
- **After 250 rooms drawn in vain** it all starts again.

### Carrying

The child takes a thing by coming near it. A picture of it shows in the
bubble at the top right. One that walks follows the child
([figures.md](figures.md#where-a-figure-goes)); Peter's wife, Miss Muffet
and the fiddlers first say where they'd like to be.

Only one can be carried. The child who takes another leaves the first in its
place, and has to go some way off before taking it back. In a house, what is
left walks or is carried out of the door, and goes to a room that had
nothing: variables 170 to 176 are the list of those. Taking something out of
doors, with nothing to leave, puts that room at the head of the list.

Whoever lacks something asks for it when the child comes near: Humpty
Dumpty for his ladder, King Cole for his pipe.

### A rhyme

The child who comes into the right room with the right thing gives it by
being there. Flag 42 is set, and the room's rhyme plays: the child walks to
a place to watch from, the words come up line by line as its tune goes, and
the figures act it out. It's timed by the clock's seconds, and always at
Normal speed.

It ends when its tune does (flag 44). The first step the child then takes
closes the words and adds one to the score, variable 3. A rhyme that is done
stays done: its room shows it put right, by a flag of its own.

### The ending

With a score of 18, flag 120 is set. The child walks alone to where Mother
Goose has space to land, in the next room if need be. She comes on her
goose, says well done, and takes the child along (logic 97). Before her
cottage the rhymes' people thank the child and say goodbye. The two fly
home, it is time to get up, and a message thanks the player (logic 102).

After it, all but starting again and quitting are turned off in the menu.

### Starting again

*F9* and "yes" start another game, at any time: the score is 0, and the
things are put in other places. The child is the same one, with no dream
before it, and stands before Mother Goose's cottage (room 32).

## In Reluva

The scripts run as they are, so there is nothing of it to write.

The random numbers' first seed is from the computer's clock, as in the
original. `reluva-tool agi play` takes one to be given, and then the things
are always in the same places
([TESTING.md](../TESTING.md#playing-from-a-list-of-keys)).

## Sources and checks

- **Where the facts come from:** logic 0; the logics of the rooms, 1 to 44,
  and of the rhymes, 51 to 93; and 95, 97 and 102. `reluva-tool agi logic`
  prints them.
- **How it was checked:** each of the 18 rhymes was recorded in the original
  and compared with Reluva, going on from the same saved game; and so were
  King Cole taking his pipe and his bowl, five of those who ask, and the
  ending until another game has started
  ([TESTING.md](../TESTING.md#against-the-original)).
- **Whole games** were played to the ending by a program of our own, with
  nine seeds. One of them is `agi.gamedata.whole`.

## Open questions

- None known.

# Clue: Master Detective: playing

> **Status:** done · **Code:** `src/engines/cluemd/game/`, `src/engines/cluemd/ui/` · **Checked against:** the original running, and its code · **Confidence:** confirmed unless marked

## Overview

Somebody has killed Mr. Boddy, in one of twelve rooms with one of eight
weapons. The players walk round the house by the dice, suggest who, where and
with what, and see each other's cards, until one of them accuses rightly.
Everybody plays at the same computer, in turn.

What the computer players do in their turns is on
[a page of their own](computers.md).

## How it works

A card's number is its place among [the cards](../formats/pictures.md#the-cards):
the rooms are 1 to 12, the suspects 13 to 22, the weapons 23 to 30. Places are
those of [the board](../formats/program-data.md#the-board).

### The random numbers

One draw gives a number from 0 to 255
([program.md](../research/program.md#the-random-numbers)). Every rule here takes
the remainder of it.

### The deal

By 0392:029c:

1. The solution: a room (a draw's remainder by 12), a suspect (by 10), and a
   weapon (by 8).
2. A suspect is drawn, of all ten. Each card goes to the next one round that
   somebody plays.
3. Each card is drawn by 31, again and again, until it's one still in the
   pack. All of them are dealt, so some may have a card more than others.

Each player's notes start with a `C` at their own cards.

One more draw says who begins: the next player after that suspect
(04b9:0793). Everybody starts in the Cloak Room.

### A turn

By 04b9:0793. The dice roll, the player's token flashes, and they move until
nothing is left of the throw, or something ends it. Then *NEXT PLAYER* is where
the dice were, and a click there ends the turn. From the start of the turn
until then, the Play menu works: that's when to accuse.

- **The dice** are both from one draw, d: the first is the remainder of d ÷ 8
  by 6, and the second that of d, each plus 1 (05fb:000f). Five pictures of
  them rolling are shown for 6 frames each.
- **The token** changes with an empty one, 10 frames each. It flashes 7 times,
  or twice in a *Fast Game*, and 4 times after a click that does nothing
  useful (04b9:000f).
- **Tokens** are drawn in the suspects' order. In a room, each has the next of
  its ten places to stand (0498:005e).

### Moving

The player clicks each step of the way, then the dice, to walk it:

- **A step** is to a place next to the last one, that the way hasn't been to
  this turn. A dot shows it, or a token's outline in a room. It takes one from
  the first die, then from the second (04b9:0bf8).
- **A click on the last step** takes it back, onto the second die unless that
  has 6 (04b9:0bbb).
- **Anybody can be passed,** but not stopped on. So the last step can't be to a
  square with somebody on it (04b9:0453), nor can the way end there. In a room
  there's space for all.
- **Any other click** on the board only makes the token flash, after the
  [bell](interface.md#the-bell).
- **Walking** takes 12 or 13 frames a step, and leaves smaller dots behind.

What ends or stops it:

| When | What happens |
|---|---|
| They come to a snoop square | They [snoop](#snooping), then choose again: the rest of the way is still chosen |
| They come into a room | They may [suggest](#suggesting), which ends the moving. If not, a click on the dice walks on |
| There's nowhere to step to | The moving ends *(from the code)* (04b9:053a) |
| One step is left, and somebody is on a square next to them | They're asked whether to stop behind them. Yes ends it |

So a throw has to be used up, but for these. A player in a room with steps
left goes back to choosing.

### Coming into a room

By 0ad1:0051, but not in a *Fast Game*. The board is shown twice as large, from
the room's own position for it, 4 lines lower. The suspect walks from the door they
came by to the room's own place, along the longer way first. A figure is
drawn at 16 times its column less 4, and 16 times its row less 28.

It walks by four pictures, over and over (0b31:010e, 0b31:024b). The four take
it a square across, or half of one up or down:

| Way | Figure, of the suspect's 18 | Pixels | Frames of the display |
|---|---|---|---|
| Right | 3 4 5 4 | 6 3 5 2 | 12 10 12 10 |
| Left | 0 1 2 1 | 6 2 5 3 | 12 10 12 10 |
| Down | 8 9 8 9 | 2 2 2 2 | 8 12 8 12 |
| Up | 6 7 6 7 | 2 2 2 2 | 12 8 12 8 |

The frames are one more than the program waits for, as drawing takes the rest
of one. The suspect then stands for 50 frames.

A room has a sound for this, one of several in eight of them, which takes a
draw (0ad1:000b, ds:320a). DOS's version plays none of them.

### Suggesting

In a room just come into, or one that somebody's suggestion has brought them to
since their last turn: that's offered before they move. By 0649:0961:

1. They choose a suspect, then a weapon. The room is the one they're in.
2. Everybody else who has one of the three cards shows one, in the suspects'
   order. Those who are out do too. It's the first in their hand; but with
   *Auto Reply* off, and more than one to choose from, an alert calls them to
   the computer to pick it.
3. The cards are shown by their backs, with whose they are. One is turned over
   while the button is held on it. All of them get an `X` in the player's
   notes, even those not looked at.
4. The suspect is brought to the room, whether anybody plays them or not.
5. If nobody had a card, an alert says so. After a computer player's
   suggestion one always comes, with the names of those who had.

### Snooping

On a snoop square, unless somebody else is on it too (0608:0009). The player
chooses whose cards to look at, and sees their backs, from any one of them on
(a draw), so that a card isn't known by its place. They turn one over by
holding the button on it. After that, only the same one can be looked at
again. It gets an `X` in their notes.

### Accusing

*Accuse*, in the Play menu, asks, then has them choose a suspect, a room and a
weapon (0392:03f9). It can't be chosen while suggesting or snooping.

- **Wrong,** and they're out: their moving ends, and they only end the turn
  (0641:000c). They get no more turns, but still show their cards. When
  everybody is out, it's back to the choice of players, with nothing said.
- **Right,** and the game shows how it was done (0ad1:0267): in the solution's
  room, from near, the murderer comes in by its first door to Mr. Boddy's
  left, takes the weapon, and he falls. After 100 frames comes an alert, then
  the question whether to print the game, and the choice of players again.

### Notes and cards

- **Show Notes** (09f5:0075) lists the 30 cards, each with a box. A click on
  the box changes it: empty, `?`, `X`, `Y`, and round again. A `C` stays.
- **Show Cards** (0392:0192) has the player's own cards by their backs, each
  turned over while the button is held.
- **Auto Reply** is each player's own, and on until they change it.

Everything a player sees is only for whose turn it is, and starts with an
alert that says whose, so that the others can look away.

### The screens of cards

By 0392:0006, with places from ds:0469:

| Cards | Where, from (16, 16) unless said | *[ Exit ]* |
|---|---|---|
| Up to 10 | 5 to a row, 64 pixels apart, rows 96 apart | (128, 88) |
| 12 rooms | 6 to a row, from (16, 24), 48 apart, rows 96 apart | None |
| Up to 3 answers | From (32, 16), 96 apart | (112, 104) |

### The history

Each suggestion and accusation is kept, with who answered, for *Print Game*
([printing.md](printing.md)) (0649:000a). There's room for 100.

### Computer players' turns

The same, with nobody to wait for:

- **No alert** says that it's their turn, but one does say it if they start the
  game.
- **The Play menu** is grey but for its tick, which is on.
- **Their way** counts the dice down, a frame for each step, but no dots show
  before they walk it (06f5:2672).
- **What they do,** alerts say: suggesting, accusing, snooping at a person, and
  [remarks](computers.md#comments). Each waits for *[ Ok ]*.
- **When one wins,** the ending comes without the alert after it.

## In Reluva

- **The rules,** without a screen: `Match` in `game/match.h`, `Walk` in
  `game/walk.h`, and `Chance` in `game/chance.h` for either random numbers.
- **The turns on the screen:** `MatchScreen` in `ui/match_screen.h`, with
  `BoardView`, `CardTable`, `ui/card_play.h`, `ui/notes_screen.h` and
  `ui/room_view.h`.
- **The random numbers** are Reluva's own, unless *Random Numbers* in the
  game's options says the original's.
- **By command:** `reluva-tool cluemd play` with `set:random_numbers=original`
  and `set:seed=` a hundredth of a second plays the same game as the original
  started then. `reluva-tool cluemd deal` prints its deal.
- **Different here:**
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice).

## Sources and checks

- **Where the facts come from:** the code at the addresses given, and the
  game running in DOSBox.
- **How it was checked:**
  - **The deal,** who begins and their throw, against the original's own code
    in an emulator: 200 deals, all the same
    ([deal.py](../../../../tools/cluemd-re/README.md#running-the-code-emu)).
  - **Where a player may step,** the same way: 3,000 made-up situations and
    20,536 clicks, none different.
  - **The screens,** against the original in DOSBox, both started at the same
    hundredth of a second and sent the same clicks: 105 screens of 12 games,
    with every kind of turn above but the one marked. 101 are the same on every
    pixel, but for a pointer that DOSBox put a pixel off in some. Of the other
    four, two were caught at another moment of a walk or a flash, and two are
    the question about printing, which Reluva didn't ask then.
  - **What moves** (the dice, the token's flashing, the walks into rooms, the
    ending), 340 pictures taken in the original in 6 games: all but those
    caught half drawn are among Reluva's, in the same order.
- **By tests:** `cluemd.unit.match` and `cluemd.unit.turns`, on data made in
  the tests; `cluemd.gamedata.game`, on the game's own.

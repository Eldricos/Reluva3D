# Clue: Master Detective: the computer players

> **Status:** done · **Code:** `src/engines/cluemd/game/` · **Checked against:** the original's own code, and the original running · **Confidence:** confirmed unless marked

## Overview

Any suspect can be *Comp 1*, *2* or *3*. A computer player keeps notes of what
it has seen and heard, and works out from them who has which card. It walks to
the rooms it knows least of, suggests what it knows least of, and accuses once
it's sure, so never wrongly.

The three levels are all the same, by a mistake in the game:
[The levels](#the-levels).

The rest of a turn is as for people: [playing.md](playing.md).

## How it works

Cards are numbered as [there](playing.md#how-it-works).

### What it knows

For each of the ten suspects, and for the solution, a computer knows of each
card that they have it, that they haven't, or nothing: 11 rows of 30 bytes, at
15 in [its record](../research/program.md#the-data), 2, 1 or 0. When the game
starts (06f5:2374) it knows its own cards, and that suspects nobody plays have
none.

A card that somebody has, nobody else has (06f5:0003). From there it goes round
these rules, in this order, until none says anything new (06f5:01eb):

1. A card that ten of the eleven haven't, the last one has.
2. The solution has one room, one suspect and one weapon; a player has as many
   cards as they were dealt. Once so many are known, the holder hasn't the
   others (06f5:0090).
3. If those known and those that could be are just enough, the holder has them
   all (06f5:0090).

### What it learns from a suggestion

**From somebody else's** (06f5:0431), it knows who showed a card, but not
which:

| Answers | What each computer player notes |
|---|---|
| None | None of the other players has any of the three cards |
| 1 or 2 | Those who didn't answer have none of the three. Whoever did, and is known not to have two of them, has the third |
| 3 | The same, for whoever asked and for the solution too. And each has only one: whoever is known to have one hasn't the other two |

**From its own** (06f5:0f8c), it notes each card and who showed it. If nobody
did, and it holds none of the three itself, they are the solution.

Two things it could learn, it doesn't:

- From its own suggestion, that those who showed nothing have none of the
  three.
- From an answer that says nothing yet, anything later: it isn't kept.

### What a card is worth

It compares cards by how much it knows of them (06f5:034c), from the least:
nothing at all (0); something (1); that another player has it (3); that it's
its own (4); that it's the solution's (5).

### Where it goes

By 06f5:2672, once the dice are thrown, and again after [snooping](#snooping)
or coming into a room it suggests nothing in:

- **Until it knows the solution's room,** to the room it knows least of, of
  those near enough for what's left of the throw. If none is, to any of the
  13, the Cloak Room too, by the remainder of a draw's lowest four bits by 13
  (097f:0583).
- **After that,** to the room it knows most of, of those near enough; or to
  the solution's, if none is (097f:0664). The Cloak Room counts here, for as
  much as the first suspect's card is worth, which looks like a mistake.

Of equals, it takes the first in the rooms' order.

**Each step** is to the place nearest to there, the first of equals, until the
throw is used up, or it comes to a room or a snoop square. How far two places
are (097f:000f) is counted without looking for a way: between squares, the
columns and rows between them; from a room, from the nearest of its doors, or
of those at the other end of its secret passage.

### What it suggests

By 06f5:211c, in any room but the Cloak Room, on coming in or when brought
there; but not in a room that isn't the solution's, if it knows which is.

**If it knows who has any room's card** (06f5:13cb):

1. The suspect worth least, looking from one drawn; and so the weapon.
2. Then, unless it [plays plainly](#the-levels): if it knows the solution's
   suspect, it changes the suspect to an *open or own* one. If not, but it
   knows the weapon, the weapon.

**If not** (06f5:18ec), it tries to learn of the room, by a suspect and a weapon
that nobody else would show:

1. If it knows the solution's suspect, any of that and its own; and so with the
   weapon.
2. If it knows neither: when it plays plainly, the suspect and the weapon that
   the fewest could still have, and that's all. When not, one of its own
   suspects, or else the one that the most could have; and one of its own
   weapons, if it has any.
3. What isn't chosen yet, first the weapon, then the suspect: an *open or own*
   one.

**Open or own:** the card that the most players could still have, if that's
three or more. If not, three times in four, any of its own; or else the one
that the fewest could have.

### The levels

"Plays plainly" is a draw that has any bit in common with the level's number
in ds:182a: FF, 0F and 00. So *Comp 1* would play plainly 255 times in 256,
*Comp 2* 15 in 16, and *Comp 3* never. Nothing else depends on the level.

But the game reads the level from bits 11 and 12 of the player's flags, while the
choice of players writes the kind in bits 13 to 15 (0452:00a0). Nothing else
writes bits 11 and 12, so they're always 0: **all three play as *Comp 1***.

Nor would the levels have made much difference. Told their level, in Reluva:

| Games | Won by *Comp 3* | Its share by chance |
|---|---|---|
| 3,000 between three, one *Comp 3* and two *Comp 1* | 34 in 100 | 33 |
| 3,000 between six, three of each | 48 in 100 | 50 |
| 800 between ten, five of each | 49 in 100 | 50 |

### Snooping

On a snoop square, alone, it looks at a card of the player it knows least of,
by the sum of their row, whoever is first of equals (06f5:11cc). The card is
the remainder of a draw by how many they have. An alert says so if that's a
person.

### Accusing

Once it knows all three cards of the solution: before choosing a way, and at
the end of its turn (06f5:249c). The game ends as with a person's, but with no
congratulations.

### Comments

With *Comments* on, computer players say something of the game, one of eight
remarks by a draw. Working things out gives them something to say (0b7a:000d):

| Weight | What they worked out |
|---|---|
| 3 | A card of the solution |
| 2 | Who has a card |
| 1 | That all of somebody's cards, or the solution's one, are known: this counts every time it's looked at |

The game keeps only one player, with the highest weight since the last remark; of
equals, a draw decides. That one says it (0b7a:0048), when a suggestion has been
made by somebody brought to the room, whether a person or a computer; or when it
has snooped itself. What they know as the game starts isn't counted.

### Games that never end

Whoever holds two of the cards suggested always shows the same one, unless
they're a person choosing by hand. So computer players by themselves can go on
asking for the same cards, and never learn the last one.

With the original's random numbers, which repeat, some games between them go
round for ever: from 11 hundredths of a second with three *Comp 1* as the first
three suspects, the same 208 alerts again and again. 5 of 800 games tried hadn't
ended after 2,000 alerts. With Reluva's numbers it's rarer: 2 of 7,000 hadn't
after 20,000 alerts, both between three players. Half the games were over
within 25 to 30 suggestions.

A person in the game isn't held up by it, and the menus work between the
alerts.

## In Reluva

- **What one knows and works out:** `Deductions` in `game/deductions.h`.
- **What they all do:** `Computers` in `game/computers.h`. It draws from the
  same `Chance`, in the original's order.
- **Their turns on the screen:** `MatchScreen` in `ui/match_screen.h`, the
  same turn as a person's.
- **The levels:** all alike, as the original's. *Computer Players' Levels*, in
  the game's options, can have them told their level.
- **By command:** `reluva-tool cluemd game` prints all that's said in one game
  between computer players, and `reluva-tool cluemd games` plays as many as
  wanted and counts who wins.

## Sources and checks

- **Where the facts come from:** the code at the addresses given. That the
  levels are never set was seen by running the choice of players (0452:00a0)
  in an emulator, choosing each kind.
- **How it was checked:**
  - **Whole games,** 800 by three to ten computer players, against the
    original's own code in an emulator
    ([computers.py](../../../../tools/cluemd-re/README.md#running-the-code-emu)):
    every alert, and with each the dice, where everybody is, and all that
    every computer player knows. All the same, with *Fast Game* and *Comments*
    on or off. In about half of them the script set bits 11 and 12, to check
    the levels.
  - **The screens,** against the original in DOSBox, both sent the same
    clicks and keys: 105 screens of 7 games, three of them with a person, who
    suggested, chose what to reply, and was snooped at. 99 are the same on
    every pixel, and 2 but for a pointer that DOSBox put a pixel off. The other
    4 are the question about printing, which Reluva didn't ask then.
  - **What moves** in a computer player's turn, 180 pictures taken in the
    original in 2 games: all but those caught half drawn are among Reluva's.
- **By tests:** `cluemd.unit.computers` and `cluemd.unit.turns`, on data made
  in the tests; `cluemd.gamedata.computers`, on the game's own.

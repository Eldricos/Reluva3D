# Family Feud: the four rounds

> **Status:** done · **Code:** `src/engines/familyfeud/game/round.h`, `src/engines/familyfeud/game/computer.h`, `src/engines/familyfeud/game/game.h` · **Checked against:** the original's own code, in whole games · **Confidence:** confirmed unless marked

## Overview

A game is four rounds of one question each, then
[Fast Money](fast-money.md) for the family with more points. One family
plays the computer's, or two families share the keyboard. A round is a
face-off, the choice to play or pass, the board, and perhaps a steal.

## How it works

The game's main routine (`0x02f9`) holds the order of it all. Waits are in
sixteenths of a second ([time-and-sound.md](time-and-sound.md)).

### Families and members

A family has five members, always in this order: father, mother, brother,
sister and boy. Family 1 is on the left. The computer's family is always
family 2, and takes one of five names in the program
([champions.md](champions.md#names)).

The father faces off in round 1, the mother in round 2, the brother in
round 3 and the sister in round 4. The boy never does.

### Points

An answer scores what its question file gives it, twice that in round 3 and
three times in round 4. Every answer opened in play goes into the round's
pot, those of the face-off and of a steal among them. One family gets the
whole pot at the round's end.

### The face-off

In `0x5f4e`. The question shows as the face-off starts, before anyone
rings.

**Who rings first,** against the computer:

- The computer draws a number from 0 to 4, and rings after 6 × (5 − it)
  sixteenths of a second: 0.375 to 1.875 s.
- The game looks at the keyboard only once in each 6 sixteenths. The
  player rings with the space bar. A space that comes in the same 6
  sixteenths as the computer's ring wins.
- Any other key is thrown away, but takes up that look: if the computer was
  to ring then, it doesn't, and rings after the sixth look instead, at 2.25
  s, unless the player does first.

Two families ring with `A` and `L`, for family 1 and family 2, in small
letters or capitals. The game waits for one of them as long as it takes.

**The answers.** The first to ring answers, with no time limit. The other
then answers too, unless the first gave the question's top answer. An
answer already opened by the other isn't taken, and is asked for again.
There are no strikes to keep: the cross shown for a wrong one is only shown.

The computer is right three times in five. If it is, it gives any of the
question's answers, each as likely, whatever its points. If that one is
open already, it takes the next on the board, or the first after the last.

**Who wins.** The answer higher on the board, not the one with more points:
half the questions have two answers with the same. A right answer beats a
wrong one.

**If both are wrong,** the families take turns to give one answer each,
until one is right (`0x0675`). The one that rang first begins. The whole
family is asked, so no member is named, and there's no time limit. A wrong
one costs nothing. The family that's right has won the face-off.

### Play or pass

The family that won the face-off chooses, with `1` to play and `2` to pass
(`0x1c2f`). The computer passes three times in five, whatever is on the
board (`0x1e69`).

### The board

The family that plays gives one answer after another, until the board is
full or it has three strikes.

- **Whose turn it is** goes round the family in its order, whoever wins the
  face-off. The first to answer is the member after the one who faced off.
- **A player** has 30 seconds for each answer (`0x1734`). When they've run
  out, what was typed counts for nothing and it's a strike.
- **An answer that's open already** costs nothing. The same member answers
  again, in the time that was left.
- **The computer** waits 30 sixteenths, then is right three times in five
  (`0x1f75`). It then opens one of the board's answers: it draws one from
  all of them, each as likely, and goes on from there to the first that's
  covered, round the end if it has to.

If the face-off has opened every answer already, nobody plays, and the pot
goes to the family that chose or was left to play.

From the second game on, an answer that's covered may count as open:
[questions.md](questions.md#marks-left-from-an-earlier-game).

### The steal

After the third strike the other family has one answer to give, its member
the same as the one who gave the last wrong one. A player has 30 seconds. An
answer that's open already is asked for again.

- **Right:** the answer opens, its points go into the pot, and the family
  that stole gets all of it.
- **Wrong,** or too late: the pot goes to the family that played.

The computer steals as it plays: three times in five.

### After a round

The answers still covered are opened one at a time, and score nothing
(`0x5557`). The next round starts by saying its number and how many answers
the question has, and waits for a key.

After round 4 the family with more points goes on to Fast Money. **If both
have the same, it's family 1** (`0x137f`).

## In Reluva

- **`Round`** knows whose turn it is, for what, and what each answer comes
  to. It has no clock: an answer that's too late is given to it as a wrong
  one.
- **`ComputerFamily`** and **`RingRace`** decide by chance what the
  computer's family does, each number drawn when the original draws it.
- **`Game`** plays the four rounds and keeps the scores.
- **`reluva-tool familyfeud play`** plays whole games by a script.
- What's seen and heard of a round is in [screens.md](screens.md) and
  [time-and-sound.md](time-and-sound.md).

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
- **How it was checked:** the original's own program, a model of these
  rules and Reluva played the same games, whole, and did the same at every
  step
  ([how](../TESTING.md#against-the-originals-own-code)). One game of two
  families was then played to its end in the running game, and scored as
  these rules say.

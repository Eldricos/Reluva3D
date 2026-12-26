# Carmen Sandiego: a case

> **Status:** done · **Code:** `src/engines/carmen/game/case.cpp`, `src/engines/carmen/game/places.cpp` · **Checked against:** runs of the original, version 1.1, played in DOSBox · **Confidence:** confirmed unless marked

## Overview

Something has been stolen from a place, and the agent has so many hours to
find out who did it and where they've gone. They follow the thief from one
place to the next by what a witness, an informant and a scanner say, enter
what they learn of them into the evidence computer until it names one
suspect for a warrant, and find the thief where they've stopped. This page
has the rules. How the player sees them is in
[chronoskimmer.md](chronoskimmer.md).

## How it works

"At random" is [the game's own random number](screen.md#chance), and the
order things are drawn in here is the original's.

### Which places are joined

A trip goes only between places that are joined. The joins are made once,
as the program starts, before anything else is drawn at random (031b:0096),
so each run of the game has its own.

- Four times, every place in turn, in the order of their
  [ids](../formats/places.md#layout), looks for another if it has fewer
  joins than times so far. It starts from any other place at random, and
  goes on from there, round all 48, to the first that has fewer than four
  and that can't be reached from it in four trips or fewer.
- So every way round takes six trips at least. Nearly every place has three
  or four joins. By Reluva's own joins for each of the 65,536 seeds there
  are, one place in 47,000 has two, and none ever has fewer. So the thief
  can always go on.
- A place's joins are listed by country. Two places of one country stay as
  the original's sort leaves them, a quicksort that starts from the first
  (138d:1356).

### Taking turns

Thieves, henchmen and a few more are drawn so that none comes twice before
all have come once (0166:17ea). A bit for each says whether it has. The draw
is at random among all of them, then goes on to the next whose bit is clear;
once there's none, all are cleared. One can be kept out of a draw.

These bits last as long as the program runs, whoever plays. Only those of
the traits told, below, are the case's own and saved with it.

### The start

By 0560:12f3 and 02fb:0008, in this order:

1. **The place:** any of the 48.
2. **The treasure:** one of the place's three. Its year is the theft's.
3. **The thief:** of the 16 [suspects](../formats/program.md#the-suspects),
   taking turns. The first of them, the gang's leader, is kept out but at
   rank 5, the highest but one. An agent of that rank who has solved 49
   cases always gets the leader *(confirmed)*.
4. **The hours,** once the player has read the alert (0560:1568). They're
   drawn evenly from a [range](../formats/program.md#the-hours) for the
   agent's rank:

| Rank | 0 | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|---|
| Hours | 28 to 40 | 26 to 42 | 32 to 46 | 38 to 50 | 43 to 53 | 48 to 56 | 52 to 58 |

### The trail

The thief makes the agent's rank and three more moves (02fb:01a0). Each
comes as the agent arrives where the thief is: the thief goes on to one of
the places joined to it, but not back to the last. So the agent is always a
trip behind until the moves are used up, the first of them at the scene of
the theft, and finds the thief at the last place.

An agent who goes anywhere else changes nothing. The thief stays where they
were, and the way there is from the place they were last known to leave.

### A trip

- **It takes** two, three or four hours, at random (0560:166a), the first
  one, to the scene, too.
- **The year** it goes to is the one in what the agent was last told, if
  the thief is there. That's by who was asked last, or the scanner if nobody
  was *(confirmed)*. Anywhere else it's any year of the place's era
  (0822:022b): 400 to 1299, 1300 to 1699, 1700 to 1899, or 1900 to 1959.

### What there is to find out

It's chosen on arrival, for the witness, the informant and the scanner in
turn (0166:12fb).

**Where the thief has just left,** all three point to where they've gone
(0166:1625):

- They use the first four of that place's clues, or more from rank 2 on:
  one more for each rank, up to eight.
- **The witness** has the clues of the place's resource + 6, and **the
  informant** those of + 7. Either comes after somebody's job (text 8030),
  and in half the cases has a word about the thief as well: one of the
  four traits besides their sex, taking turns within the case, in one of
  the phrases there are for what theirs is (texts 8010 to 8025).
- **The scanner** finds one of the place's objects (+ 8). The first is the
  one in its picture, which is shown. The others are named after a phrase
  (text 8045).

**Where the thief is,** they hide with one of the three, at random. Each of
the others has a warning (texts 8036 to 8038, with one of 8035 in its
middle), one of six accomplices, and one of four voices for them, all taking
turns, and never the same for both.

**Anywhere else,** all three know nothing (texts 8032 to 8034).

### Searching

By 0166:000a:

- **It takes** an hour for the first search at a place and for the
  scanner's, and two for any other. The object in the picture takes one, a
  hint about where it's from two more, and one about when four more.
- **A henchman** turns up at the first search of each place where the thief
  has just left, but for the scene: one of seven, with one of five tunes,
  each taking turns. While the thief has made no more than two moves, the
  agent is told they're on the right track.
- **An accomplice** turns up the first time their warning is given.
- **The thief** is found by whoever they hide with, at once and for no
  hours, but never by a place's first search (0166:0051). If that's the
  one asked first, they change places with another, at random.

### The evidence

What the agent knows of the thief is five entries: sex, hair, eyes,
favourite artist and favourite author. A press goes on to the next that an
entry can be, and after the last to nothing (0560:1ba7).

Computing (0560:1ccc) looks for the suspects that every entry made is true
of. It takes an hour, unless nothing is entered:

- **Just one:** there's a warrant for them, in place of any other.
- **None, or more:** it says so, or lists them. A warrant there was stays.

Nothing says whether what's entered is true of the thief.

### The end

By 0166:04f7:

| How | What comes of it |
|---|---|
| The thief is found, and the warrant is for them | Won. The agent has solved one case more, and it's written on the [roster](../formats/saves.md#the-roster) at once |
| They're found, and there's no warrant | Lost |
| They're found, and the warrant is for someone else | Lost |
| No hours are left | Lost, as soon as what the agent is doing is over. A trip that takes the last of them leaves none to search with |
| The agent gives it up | Another case comes, with nothing said of this one |

Unless it's won, the thief can come up again before the others have. What a
solved case does for the agent is on [a career's page](career.md).

### Saving a case, and going on with it

By 0560:050d. A case is [written](../formats/saves.md#a-saved-case) in the
first place no agent has, with the joins between the places. An agent who
has one is asked about it when they next sign in (0560:1272):

- **If they want it,** it's as it was left, but for three things. What the
  witness, the informant and the scanner know is drawn again. A henchman
  turns up again at a place where one had. And the trip back to where the
  agent was takes no hours, and goes to the same year.
- **If they want a new case,** the saved one is gone.
- **Either way** the agent has none from then on, and the roster is written
  at once. So a case can be gone on with only once, unless it's saved again.

The joins stay those of the saved case for the rest of that run of the
game.

## In Reluva

`Case` has all of this apart from how it's shown, `Places` the joins, and
`Variety` the taking turns; the latter two last as long as the game runs, as
in the original. From the same random number they draw what the original
does, if they're called in its order.

A saved case with something in it there can't be, such as a place joined to
itself, is taken for one that can't be read
([formats/saves.md](../formats/saves.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above.
- **How it was checked:** the original was played in DOSBox nine times from
  one start, by a beginner or by an agent of rank 1, about 320 presses in
  all. Among these were cases won, lost in each way, and given up, and all
  the menus. To see every henchman and accomplice sooner, some of
  the hours, the thief's moves, the warrant and the bits for taking turns
  were changed in its memory on the way. The same was done in Reluva, from
  the same random number. At the 221 points where the original's memory was
  read, the hours, the places of the agent and the thief, and the random
  number were the same, and so were all 48 places' joins.
- **The hours of ranks 2 to 6** were the same in a run with a case at each
  ([career.md](career.md#sources-and-checks)).
- **The clues at every rank,** and the leader for an agent with 49 cases,
  were the same in seven runs from the start of a case, with a made-up
  roster: all three sources at each of its first four places. So was what
  hangs on the random number, read 35 times in each. Of 917 photographs,
  897 are equal to one of Reluva's screens.
- **Saving** was compared in four more runs: a case saved on its third trip,
  and that one gone on with, given up for a new one, and cut short so that it
  couldn't be read. The random number and the places were the same all along.
  Of 158 photographs, 149 are equal to one of Reluva's screens; the other
  nine were taken while the original was drawing, or as a run began or ended.
- `carmen.unit.cases` checks the rules at every rank, `carmen.unit.career`
  has cases saved, gone on with, given up and damaged,
  `carmen.gamedata.case` plays a case won and one lost in each way, and
  `carmen.gamedata.saving` one that's saved and gone on with
  ([TESTING.md](../TESTING.md)).

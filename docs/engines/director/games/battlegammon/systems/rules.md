# Battlegammon: the rules and the computer player

> **Status:** done · **Code:** `src/engines/director/battlegammon/` · **Checked against:** the library itself, run in the x86 emulator · **Confidence:** from the code unless marked

## Overview

The board, the dice, what may be moved, the doubling, the score, undo,
saving and the computer's moves are all in one library, an Xtra that adds
25 commands to Lingo. The scripts only show what it answers.

## How it works

In `Notify.x32`, loaded at 0x10000000 and linked on 12 April 1999.

### Where things are

About 28 KB of it, 85 functions compiled without optimisation, is the
game's. The rest is Visual C++'s library and Macromedia's interface.

| Addresses | What |
|---|---|
| 0x10001510 to 0x1000791e | the rules, the flow of a game, saving, the places' files |
| 0x10007fca | the commands, called by number |
| 0x1000a3e5 to 0x1000bd71 | the choice of a move |
| 0x10033b00 | the game's state, about 740 KB, most of it the history |

### The commands

The library lists them itself, with their parameters:

| Command | What |
|---|---|
| `bgStart` | starts a game: the board, then each player's level and name |
| `bgStop` | nothing |
| `bgNextStep`, `bgPrevStep` | plays the move just made on the stage, or one of the computer's; undoes one |
| `bgChangeCourse` | throws the dice for the next player; with 1, only if that is the computer; after a victory, starts another game |
| `bgMaybeDouble` | with a first 1, offers a double; else takes it (a second 1) or refuses it |
| `bgChangeView` | the view and the home zone |
| `bgSetStounPosition`, `bgGetStounPosition` | where a piece was put; where it stands |
| `bgLoadGame`, `bgSaveGame` | saved games ([bbg.md](../formats/bbg.md)) |
| `bgGetLabel`, `bgGetViewType`, `bgGetViewPoint` | the board's frame, view and home zone |
| `bgGetAutonext` | whether to go on without the player |
| `bgGetRollDice`, `bgGetDouble`, `bgGetUndo`, `bgGetWins` | what the dice, the cube, the undo button and the victory show |
| `bgGetLastMoveStoun`, `bgGetLastBeatStoun` | the piece just moved; those just hit, up to four |
| `bgGetNamePlayer`, `bgGetLevelPlayer`, `bgGetScopePlayer` | a player's name, level and score |
| `bgGetMessage` | the line of text to show |

The score is spelled "scope" and a piece "stoun" all through.

Player 1 is black and plays first; player 2 is white. A player's pieces
are numbered from 0 along black's points, then those borne off, then
those on the bar. The longer answers are texts:

| Command | The answer |
|---|---|
| `bgGetStounPosition` | `Stone N12 x= 57 y= 75 Lock= 0 Home= 0`: N is the line in the places' file ([cfg.md](../formats/cfg.md)), 25 to 28 for home and the bar; a locked piece can't be dragged |
| `bgGetRollDice` | `RollDice =` and four pairs, a die left to play (0 once played) and the same as thrown; then 1 if they were just thrown |
| `bgGetDouble` | `Double =`, whether a person may offer, how often it was doubled, whether a person is asked, who offers (0 the computer, 1 or 2 a person), who offered last (0 or 1; -1 nobody) |
| `bgGetWins` | `Wins =`, whether it's won, whose turn or victory it is (0 or 1), whether the turn ended with dice left |
| `bgGetLastMoveStoun` | the player and 0; or 1, the piece, and where from and to on the stage. Only the computer's: a person has moved the piece already |
| `bgGetLastBeatStoun` | the player and 0; or 1, the piece that hit and where it is, the piece hit and its place on the bar, and 1 if the mover went on from there |

The library's format for the dice has a tenth number it gives nothing
for.

### Where a piece is put

`bgSetStounPosition` is called for every piece with its place on the
stage. The point it belongs to is the first, along the lines and then its
own bar, with any of its 15 places near (0x10006dd7): from half a piece
before the place to a whole one after it, the piece being 30 by 30, or 20
wide in 3-D. Near none, it counts as borne off.

`bgNextStep` then compares the mover's pieces with where they were. One
point has to have lost one piece and one gained one; else, or if the move
isn't allowed, it is an "Illegal move" and the pieces go back.

### The moves

A piece may go as far as one die, or as several of those left, stopping
where each would take it (0x1000367e, 0x10003a8f):

- With a piece on the bar, only that one may move.
- It can't stop on a point where the other has two pieces or more.
- A single one there is hit, and goes to the bar. Of the ways to one
  place, the one that hits the most is taken.
- With all pieces in the home table, points 19 to 24, one may be borne
  off, by its own number or, from the furthest point back, by a higher
  die.

A turn ends when no die left can be played. Nothing makes a player use
both dice where one move would allow it, or the higher if only one can be
played, as the usual rules do.

### Chance

`rand()` is Visual C++'s (0x1000bd90). It is seeded with `GetTickCount`
as a game starts, the first, the next or a loaded one (0x10001a21). With
the clock fixed, a game repeats.

A number below `n` is `rand() * n / 32767`, in whole numbers
(0x10001561), and a die is that for 6, plus 1 (0x100015cb). `rand()` can
be 32,767 itself, so once in 32,768 a die is a 7. Nothing in the roll
stops it.

A roll is four numbers: the two dice, and the same two again for a
double, or 0. A number played is set to 0.

### Winning

A player wins with all 15 pieces borne off. The points (0x1000311f), the
last that holds:

| The loser | Points | The message |
|---|---|---|
| has borne off a piece | 1 | "wins!" |
| has borne off none | 2 | "wins with a gammon!" |
| and has a piece short of their home table | 4 | "wins with a backgammon!" |
| and has a piece on the bar | 8 | "wins with a triple!" |

They are doubled for each time the stake was. A game given up at a double
is worth 1, doubled the same way. The winner has the first throw of the
next game.

The points are paid each time the state is shown while the game is won
(0x100032d3): changing the view, undoing the last move or opening a game
saved then pays them again.

The manual says otherwise: 3 for a backgammon, which is a piece left on
the bar or in the winner's home table, and no "triple".

### Doubling

After a turn, before the next throw, the stake can be doubled. The first
offer is for whoever is to throw, then the two take turns. The other
takes it, and the stake is doubled, or gives the game up.

The computer thinks about it each time the dice are to be thrown, whoever
is to throw them (0x10004472), up to six doublings; two people can go on.
It counts how far each player's pieces have to go (0x1000ab74). It
offers in any of these cases, "safety" being that of the next section:

- it has under 50 to go, is within 10 % of the other, and twice its
  safety, plus 2, is above the other's;
- it has under 30, is 1 to 7 % behind, and both are quite safe;
- it has under 40, less than the other, and is safer.

It takes one unless it has 60 % less to go than the other, or better
still. That is the wrong way round: it refuses when it is winning.

### The computer

Levels 1 to 3 are Beginner, Intermediate and Advanced. It lists all it
can do with two dice (0x100041ff), in both orders, and judges the board
each leaves (0x1000adf5) by:

- **Shape** (0x1000b721): the pieces borne off, and for each point with
  two pieces or more 2, past the 12th 4, at home 8. Once the players have
  passed each other, 21 for a piece borne off and 1 for any other.
- **Safety** (0x1000b48e): 0 or below, from the pieces on the bar and
  those alone with the other's pieces ahead of them. By a slip it is
  multiplied by the other's pieces on the bar and by its own pieces alone
  at home, so it is mostly 0.
- **Threat:** the other player's safety, without its sign.

It looks at the best 20 by each. Beginner uses shape and threat,
Intermediate shape and safety, Advanced all three (0x1000a3e5):

1. The first that is the best by all it uses.
2. Else those near the best by the first two of them, in the upper half
   of either list: within 20 % (Advanced 5 %), then 1 % more at a time up
   to 50 % (Beginner) or 40 %. One of them is drawn.
3. Else one is drawn from the first quarter by shape and by safety.

It plays that one's first move, and thinks again for the next die.

Two slips are in how it judges: a second piece counts as hitting when the
first one's point has a piece to hit, and Advanced draws from a list by
the length of another.

#### More than 20 plays

It keeps 20 of a list but goes through as many as were put in, which in
one choice of four is more. It then reads on in memory: a list is 82
numbers (the way it is judged, its count, then 20 plays, 20 shapes, 20
safeties and 20 threats), and the lists lie one after the other on the
stack. So a shape is taken for a play's number, and a play is judged by
what isn't its worth. In about one such choice of 600 this changes what it
does.

A number taken so can be past the last play. The library then finds what
is left there from before: nothing, and it moves nothing and thinks
again, or a play of an earlier turn, which it makes if it is allowed.

## In Reluva

| File | What |
|---|---|
| `rules.cpp` | the commands as the scripts call them, and where pieces stand |
| `game.cpp` | turns, doubling, the score, undo |
| `board.cpp` | the pieces, the dice, what may be moved |
| `computer.cpp` | the computer's choices |
| `save.cpp` | saved games ([bbg.md](../formats/bbg.md)) |

All is as in the library, its slips in judging and its reading past the
lists too, as they are how the computer plays: `Lists` holds the numbers
in the library's order. What was fixed is in
[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#bugs-fixed).

## Sources and checks

- **Where the facts come from:** the library, disassembled, at the
  addresses given; the scripts that call it
  ([movies.md](movies.md)); the manual.
- **How it was checked:** `reluva-tool director rules` runs the library's
  own code in [the x86 emulator](../../../../../common/x86/README.md) and
  plays the same games with both, on the same clock: two people, a person
  and the computer, or two computers, at every level and on every board,
  with moves that aren't allowed, doubles, undo, other views, and games
  saved and opened. After each command every answer is compared, and the
  random numbers' state; the saved games byte for byte. In 910 runs of
  two games each, about 300,000 commands, all was the same but in three:
  there the library made a play left from an earlier turn
  ([above](#more-than-20-plays)). That it is left from before is
  *(inferred)*: ours found no play by that number, and the library made
  one.
- A run stops where the library would throw a 7, and a game isn't opened
  at a turn's end: there ours differs knowingly. Neither is anything done
  after a victory but starting the next game.

## Open questions

None.

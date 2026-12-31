# Battlegammon: the rules and the computer player

> **Status:** partial · **Code:** `src/engines/director/battlegammon/rules.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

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

The library lists them itself, with their parameters. By what they do,
from their names and what the scripts do with them *(inferred)*:

| Command | What |
|---|---|
| `bgStart` | starts a game: the board, then each player's level and name |
| `bgStop` | ends it |
| `bgNextStep`, `bgPrevStep` | goes on after a move; undoes one |
| `bgChangeCourse` | rolls, or passes the turn |
| `bgMaybeDouble` | asks for, takes or refuses a double |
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

### Chance

`rand()` is Visual C++'s (0x1000bd90). It is seeded with `GetTickCount`
at 0x10001a21, as a game starts, as one is loaded, and in the code that
passes the turn (0x10004372). With the clock fixed, a game repeats.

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
is worth 1, doubled the same way *(inferred)*.

The manual says otherwise: 3 for a backgammon, which is a piece left on
the bar or in the winner's home table, and no "triple".

### The computer

Three levels, 1 to 3: Beginner, Intermediate, Advanced. How each picks a
move isn't worked out.

## In Reluva

`Rules` answers the scripts as far as opening a board: a new game's
opening position, a saved one's last position, where each piece stands in
each view, the names, levels and scores. Every piece is locked and the
dice show ones. A throw, a double, undo and saving do nothing but tell the
player that they aren't there yet.

The rest is to be written new, and the library's own code run in
[the x86 emulator](../../../../../common/x86/README.md) to compare with.
`random::msvcRand` is the same `rand()`
([random.md](../../../../../common/random.md)).

## Sources and checks

- **Where the facts come from:** the library, disassembled, at the
  addresses given; the scripts that call it
  ([movies.md](movies.md)); the manual.
- **How it was checked:** the state's fields against the saved game on
  the CD ([bbg.md](../formats/bbg.md#sources-and-checks)). Nothing was
  run.

## Open questions

- What follows a die of 7.
- What may be moved: how far it keeps to the rules in the manual, such as
  playing the higher number when only one can be played.
- How the computer picks a move, and when it doubles.

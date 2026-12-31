# Parker Brothers Classic Card Games: the games' ends and high scores

> **Status:** partial · **Code:** `src/engines/hasbroclassic/formats/saves.cpp` · **Checked against:** whole games of all nine, played in Reluva; not the original on Windows · **Confidence:** confirmed by those runs unless marked

## Overview

When each game is over, and what the program counts for its *High Scores*.
All of it is the program's own work: Reluva only reads the counts, for
its tests.

## How it works

### When a game is over

| Game | It ends when | Read at |
|---|---|---|
| Gin Rummy | Someone has 100 points | 0x504b9f |
| Free Parking | Someone's *This Game* is 200 | 0x4e84c6 |
| Spades | A team has 500 points, and more than the other | 0x52815e |
| Rack-O | Seen at 500 points | Not found |
| Hearts | Someone has 100 points; the fewest wins | 0x514b05 |
| Rook | Not traced | |
| Cribbage | Someone has 121 points | 0x52d274 |
| Mille Bornes | A side has 5,000 points, over several hands | 0x4dc8ea |
| Solitaire | All 52 cards are home (0x4fd668), or the player gives up (0x4fda06) | |

A box then says *End of Game*, with the scores, and asks *Play again?*.
*Yes* deals again, and *No* goes back to the choice of game.

### Solitaire's rules

- **Draw Three** goes through the deck as often as wanted, **Draw One**
  once (0x4fcef5).
- A column's cards that lie face up move together, never some of them
  (0x4fc59e) *(from the code)*.
- A card left uncovered is turned by a click on it.

### High scores

The program keeps, for each player, game and variation, how many games
they've played and won, and the hardest computer level they've beaten
(0x55ea79). *High Scores* shows them, with the share won. There are no
points in it.

What counts as a game isn't always one:

- **Cribbage:** a loser with fewer than 91 points makes it two games, for
  both players, fewer than 61 four, and fewer than 31 eight
  (0x52d296 to 0x52d2df). Seen for two and four.
- **Mille Bornes** counts each hand in which somebody goes the whole way
  (0x4e1e84 to 0x4e1ee3), not the game, and as won by that side whatever
  the points.
- **Playing in teams,** in Mille Bornes, Spades and Rook, the side that
  wins has one game counted, and the side that loses two (0x55ebca): the
  count is made once for each winner, and each time for everybody but
  their partner. It looks like a slip *(inferred)*.
- **Solitaire:** a game won was counted twice, both times it was seen; it
  isn't known if that needs more than the last card's click
  *(seen, not traced)*. One given up counts once.

## In Reluva

`readResults` reads the counts from `Player_Card9.dat`
([dat.md](../formats/dat.md)). `reluva-tool hasbroclassic play
-until-played` looks for one going up, to know that a game is over.

## Sources and checks

- **Where the facts come from:** `ClassicCard.exe`'s code at the addresses
  given, and whole games played with `reluva-tool hasbroclassic play`.
- **How it was checked:** `hasbroclassic.gamedata.whole_gin_rummy` and the
  others like it play each game to its end
  ([TESTING.md](../TESTING.md)).

## Open questions

- How many points end each of Rook's variations.
- Whether the original counts a won Solitaire twice as well.

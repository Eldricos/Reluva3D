# SimCoaster: keeping the players

> **Status:** partial · **Code:** `src/engines/tpw/players.cpp` · **Checked against:** a recording · **Confidence:** inferred unless marked

## Overview

The Personnel File ([personnel-file.md](personnel-file.md)) has four
slots for players, kept from one game to the next: the recording starts
with a player who has played before, deletes them, and makes another.
Where the game keeps them isn't known, so Reluva keeps them in a file of
its own.

## How it works

What the game keeps of a player, as the Personnel File shows it: their
name, rank, golden tickets, shares owned and the share price, each
world's challenges won and whether it's open, and their current
objective (none until their first game). It must keep their parks too,
for "Load A Game" and "Resume this game", and one for each world
they've played ([below](#a-park-kept-per-world)); how isn't known.
Reluva keeps a player's saved games in files of its own, by their name
([saving.md](saving.md)).

### A park kept per world

Each world has its own park, kept as the player left it, with its own
money, clock and inbox: the second recording leaves Land of Invention on
1 November 2002 with § 5,336 for a new Polar Zone park, § 50,000 on 9
January 2000 (`ch013` 5:20 to 6:15), and comes back by the Overview Map
at 55:00 to its park on 6 November 2002 with § 6,549, its paths, rides
and lake as they were. Polar Zone's Message Center holds only its own
messages *(confirmed)*. The few days between seem to be those the park
ran after the 5:20 save, before the objective's letter took the player
on, so its clock stands still while the player's away *(inferred)*.
What's the player's rather than the park's is theirs wherever they are:
the park comes back with the golden tickets they have now, 7, not the 8
it was left with *(confirmed)*, and their rank, shares and challenges
*(inferred)*. A kept park opens straight on the park after the loading
screen, without the fly-in or the briefing *(confirmed)*.

Reluva keeps each park as it's left, by travel, Load Game, Select A New
Player or quitting, as a save of its own in the `parks` folder of the
game's save folder, one a player and world, which Load Game doesn't
list; a player without a file has theirs kept while the game runs. Going
to a world, from the front end or the Overview Map, takes up its park if
there's one, with the player's standing and objective as they are now.
A park lost to bankruptcy or the sack isn't kept, so the next is new,
and deleting a player deletes their parks *(guessed)*.

Neither the installed game nor its CD has a player's file to read: the
install's `Data` holds no file written by the game (`PreBuilt/prebuilt.TPWS`
is a park the game ships). The game may write one when a player is
made, or keep players in the Windows registry. A copy of the game that
has been played would settle it.

## In Reluva

The players are kept in `players.txt` in the game's save folder (the
launcher's for the game), written whenever one is made, deleted, or
given their first objective (`src/engines/tpw/players.cpp`), and as a
park closes, with its objective, golden tickets, worlds opened and share
price ([missions.md](missions.md), [finance.md](finance.md)). Its lines:

```
# Reluva's SimCoaster players: docs/engines/tpw/games/simcoaster/systems/players.md
player 0
name No Self
rank 1
golden-tickets 0
shares-owned 1000
share-price 100
world 0 1 0
world 1 0 0
world 3 0 0
objective 0 0
```

- `player <slot>` (0 to 3) starts a player; the lines after it are
  theirs. A slot not in the file is empty.
- `name`: the rest of the line, as typed (UTF-8).
- `rank`: in `PROMOTIONLEVELS.str`; `golden-tickets`, `shares-owned`,
  `share-price`: numbers.
- `world <theme> <open> <won>`: a world by its `THEMENAMES.str` number
  (0 Land of Invention, 1 Polar Zone, 3 Arabian Nights), 1 if open, and
  its challenges won.
- `objective <mission> <theme>`: in `OPERATION.str` (−1 none) and where.
- `challenges-won <n>...`, `challenges-failed <n>`: the challenges won, by
  their numbers in `Challenges.sam`, and how many failed
    ([challenges.md](challenges.md)); a world's line counts its won.
- `rides-activated <id>...`: the special rides activated, by their
  objects' numbers ([special-rides.md](special-rides.md)).

Lines it doesn't know are passed over, and what a player's lines leave
out is a new player's, so a later Reluva can add to them. The shares
issued and each world's number of challenges come from the settings,
not the file. Without a save folder, the players last only while the
game runs.

`reluva-tool tpw front-end-run <game folder> [seconds] -save <folder>`
runs the front end headless keeping its players in a folder. The unit
tests (`tpw.unit.ui`) write players and read them back; `tpw.unit.park`
keeps parks, finds them by player and world and forgets them, and takes
a kept park up with the player's objective moved on.

## Sources and checks

- **Where the facts come from:** the recording (1:04 to 1:22): a player
  who had played, deleted; a new one made, with no objective; the
  installed game's files; the second recording's two parks (`ch013`).
- **How it was checked:** `front-end-run` twice on one save folder: the
  first makes "Tester" and gives them "Operation Expand!", the second
  shows them in the first slot, as the recording shows its player.

## Open questions

- Where and how the game keeps its players and their parks; whether a
  park's clock runs at all while the player's away, and what becomes of
  a park lost to bankruptcy.
- Whether a player's objective is set when they enter their first game
  (as Reluva does), or later.

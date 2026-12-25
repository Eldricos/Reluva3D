# Wheel of Fortune: champions

> **Status:** done · **Checked against:** the running original, its file read after each game, and the code · **Confidence:** confirmed

## Overview

The people who have won games, how many, and what they've won in all: the
ten best, kept in [`CLIST.DAT`](../formats/clist.md) from one day to the
next.

## How it works

### Coming back

- As a game starts, the list is read from the file (`0x4460`). If it has
  anyone, each person is asked whether they're on it (`0x373c`).
- They pick their place with Up, Down and Return, or F1 if they aren't
  there (`0x467d`). The board isn't drawn again after F1: the name is asked
  for on a black screen.
- **Being picked takes them off the list,** in memory (`0x47ad`).

### Winning

- **A person who wins** has their visits and winnings added up, and is put
  back in the list by winnings, before any equal to theirs (`0x4818`). The
  list is saved. Past ten, the last is dropped; someone who'd
  come after a tenth isn't added, and nothing is saved.
- They're a champion whether or not they win the bonus round: its prize is
  only part of the winnings.

### Not winning

- **A returning champion who loses is gone:** the list is saved without
  them, when another person wins or the computer does (`0x2079`).
- **After a tie,** or without a place for the winner, it isn't saved, so
  they're still there next time.
- **The list shown after a game** is the one in memory: without those who
  played, even where that wasn't saved.

## In Reluva

- `src/engines/wof/game/rules.cpp` gives a champion their place;
  `new_players.cpp` asks who's back, and `game.cpp` keeps the list from game to
  game.
- **It's saved** when the original's is, in a `CLIST.DAT` of the same layout in
  Reluva's own folder for the game (`src/engines/wof/saves.cpp`). Until there
  is one, the list starts as the copy's own, which is never written to.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
- **How it was checked:** games in the original were played again in Reluva
  ([playing.md](playing.md#sources-and-checks)), and the original's file
  compared at the end: a new champion, one who came back and won, one who came
  back and lost, a list of ten with a place for the winner, before two with
  as much, and one without.

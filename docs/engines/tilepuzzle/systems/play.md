# Tile Puzzle: playing a level

> **Status:** done · **Code:** `src/engines/tilepuzzle/game/playthrough.h` · **Confidence:** Reluva's own

## Overview

What the game does around the [rules](rules.md) while a level is played:
going back a move.

## How it works

### Going back

*Rewind* takes back the last move: the level is as it was when the player set
off for it, with everything that has happened since undone, the time too. Held
down, it takes back one move after another, to the start of the level. It works
after losing as well.

Time then stands still, and the status bar says *Move to go on*: moving starts
it again, and so does *Select*, for waiting where one is.

A **move** is setting off for another cell. Being carried on by ice, rollers or
a teleporter isn't a move of its own, nor is pushing against something that
doesn't give.

A win counts as if the moves taken back had never been made: they aren't in the
recording.

## In Reluva

`Playthrough` holds the level and what has been held on each tick. The rules
have nothing random in them, so it goes back by playing the recording again.
To be quick about it, it starts from the last of up to 64 copies of the level
kept on the way, two seconds apart at first and further in a long game.

## Sources and checks

- **Where the facts come from:** all of it is this engine's own.
- **How it was checked:** `tilepuzzle.unit.solutions` goes back through games
  with every kind of move, after a loss, and through one of 1,500 moves, and
  compares each stop with how the level was; `tilepuzzle.engine` does it with
  the keys.

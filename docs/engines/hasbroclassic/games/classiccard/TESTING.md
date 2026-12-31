# Parker Brothers Classic Card Games: testing

## Automated checks

### Unit tests

`tests/engines/hasbroclassic/unit/`, a file per topic, each a suite
`hasbroclassic.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `hasbroclassic.unit.detection` | The engine is registered, and doesn't take an empty folder for a game |

### The basic engine test

`hasbroclassic.engine` (`tests/engines/hasbroclassic/engine.cpp`), without the
game's files: so far it only checks that an empty install isn't taken for a
game, against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

Everything about the game: nothing recognises or runs it yet.

## A playthrough by hand

Not yet: there's nothing to play. The checklist comes with the hosted game
([PLAN.md](PLAN.md#phases), phase 4), starting from the clicks in
[research/trial.md](research/trial.md#the-clicks).

## Last checked

Not yet.

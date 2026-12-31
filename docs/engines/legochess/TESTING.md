# LEGO Chess: testing

## Automated checks

### Unit tests

`tests/engines/legochess/unit/`, a file per topic, each a suite
`legochess.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `legochess.unit.detection` | The engine is registered, and doesn't take an empty folder for the game |

### The basic engine test

`legochess.engine` (`tests/engines/legochess/engine.cpp`), without the
game's files: an empty folder isn't taken for the game, against its record
(`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

Everything of the game: nothing of it is recognised or run yet.

## A playthrough by hand

For when the game runs, in the order a player meets it:

- [ ] The logos and the intro, each skipped and watched through.
- [ ] A new player made; two players made, and each picked again later.
- [ ] The tutorial: every lesson, and the puzzles.
- [ ] A quick game on each set (Pirates, Western, Traditional), at the
  easiest and hardest levels, to a win, a loss and a draw.
- [ ] Each kind of capture's animation, both colours, on Pirates and
  Western; castling, en passant and promotion.
- [ ] The game's own help: possible moves, taking a move back, making the
  computer move.
- [ ] Two people at one computer.
- [ ] Each story to its end, with its movies for winning and losing.
- [ ] A game saved, left, and loaded again.
- [ ] A certificate.
- [ ] A network game.
- [ ] Each renderer, and each screen size it offers.
- [ ] Music, sounds and speech, and their volumes.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | Nothing yet |

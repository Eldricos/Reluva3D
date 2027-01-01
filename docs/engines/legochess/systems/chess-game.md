# LEGO Chess: a game of chess

> **Status:** partial · **Code:** the game's own program, hosted; no code of Reluva's · **Checked against:** the program running in Reluva, and its code · **Confidence:** confirmed unless marked

## Overview

What a player can do in the throne room and at the board, and where the
game's rules are its own. How the computer chooses its moves hasn't been
looked into.

## How it works

### The throne room

Each thing in it is a door to something, named at the bottom once the view
has turned to it:

| Thing | What it opens |
|---|---|
| The curtain | Story game |
| The small table | Quick game |
| The book on the stand | The tutorial ([tutorial.md](tutorial.md)) |
| The window | Network game ([network.md](network.md)) |
| The book on the floor | The scrapbook: the captures seen, each to play again, and the awards ([certificates.md](certificates.md)) |
| The chest | Load game |
| The crystal ball | Settings |
| The portrait | Credits |

### At the board

- **The left button, Options:** resign, arrange the pieces, swap sides,
  save, load. In a story only resigning, saving and loading.
- **The player's own portrait, Help:** change the pointer, show a
  piece's possible moves, give a hint, take back the last move. Against the
  computer, taking back undoes its move too.
- **The right button** changes between the board in 3D and a flat one.
- **After *Arrange pieces*** moves can't be taken back (0x42bed0,
  0x40c17e).
- **A hint** lights the piece and its square; the move is still the
  player's to make.

### Settings

F1 opens them in a game, without the time limit. Each rule can be turned
off: en passant, castling, promotion. Moving a piece once touched can be
required. The time limit is for each move, in seconds, or for the game,
in minutes; who runs out of it loses.

### Draws

Found before each move (0x40ce30), and said at 0x427210:

- **Stalemate,** and two bare kings, which are given stalemate's words.
  No other pair too weak to mate counts.
- **Repetition:** once a position has been on the board three times
  *before*, so at its fourth, not its third. The position the game
  starts from isn't counted.
- **Fifty moves** each without a pawn moved or a piece taken, and one
  more: at the 101st move of the two sides' together.

### Captures

On the Pirates and Western boards each capture is a short scene, by the
piece that takes and the piece taken, the same for both colours: 30 on
each ([cut.md](../formats/cut.md)). Space skips it (0x4106ea). The
Traditional set has none. En passant has the scene of a pawn taking a
pawn.

## In Reluva

The program does it all.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses
  above, and games played.
- **How it was checked:** by script, looking at the pictures: games against
  the computer won and lost; mates, a stalemate and a repetition between
  two players, the repetition at the move the code says; fifty moves from
  a saved game made for it; all 30 captures
  of both sets by both colours; each kind of promotion; castling both
  ways; each button above; a time limit for each move run out.

## Open questions

- Two bare kings haven't been played to.
- How the computer plays, and what its levels change.

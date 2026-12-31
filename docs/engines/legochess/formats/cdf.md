# LEGO Chess: the tutorial's puzzles (`.cdf`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/chess.cpp` · **Checked on:** the English release, both files (December 2026) · **Confidence:** from the code

## Overview

`tutorial/puzzles1.cdf` and `puzzles2.cdf`: the questions the tutorial
asks on a board, and what the king says to every wrong answer. The
program doesn't work out whether a move is right; it looks it up here.
The lessons round them are code (0x443b30). `Tutorials.lcd`, in the
install, isn't named in the program *(seen, not traced)*.

## Layout

128 puzzles, one after another, some unused:

| Size | Field |
|---|---|
| 32 | the board: 4 bits a square, the high ones first, along each rank from a8 |
| 1 | what's asked: 0 nothing (unused), 1 where a given piece goes, 2 to choose a piece and then its square |
| 1 | 1 if the other side is to move |
| 2 | the given piece's file and its rank from the top, 255 for none |
| 1 | how many pieces have answers |
| 66 each | the answers |

On the board 0 is empty, 1 a pawn, 2 a rook, 3 a knight, 4 a bishop, 5 a
king and 6 a queen; 8 more for the other colour.

A piece's answers are its file, its rank from the top, and a byte for each
square: 0 for right, otherwise the number of what's said.

What's said is in a table in the program (0x47c250), of 12 bytes for each
number: a counter, how many ways there are to say it, and its name. The
sound is the name and two digits, `PM_Back01.wav`.

## Behaviour

The file is read at 0x43fc70 and a puzzle asked at 0x4408f0. More than 16
pieces' answers aren't used.

## In Reluva

`parsePuzzles()` reads a file, and `puzzleHint()` has the names of what's
said. The viewer's fourth page shows each puzzle, with the right squares
marked for one of its pieces.

- `reluva-tool legochess puzzles <file.cdf>` lists the puzzles, and with a
  number after it shows that one's board and answers.

## Sources and checks

- **Where the facts come from:** the program, at the addresses above.
- **How it was checked:** both files read exactly to their end, 199 and
  324 pieces' answers; the pawn's, the king's and other pieces' right
  squares are chess's own; `legochess.unit.chess`.
- The first boards of `puzzles2.cdf` have their kings and queens the wrong
  way round, as the makers left them.

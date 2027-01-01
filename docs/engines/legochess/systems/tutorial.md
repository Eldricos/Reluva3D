# LEGO Chess: the tutorial

> **Status:** partial · **Code:** the game's own program, hosted; no code of Reluva's · **Checked against:** the program running in Reluva, and its code · **Confidence:** confirmed unless marked

## Overview

The King teaches chess from three books, in sessions: he talks, asks
questions on a board, and plays small games, the *showdowns*. What a pupil
gets wrong is counted, and each book finished earns a crown. The three
together earn the King's certificate.

## How it works

### The books

| Book | Chapters | Sessions |
|---|---|---|
| The basics | 16 | 0 to 40 |
| Advanced Rules: en passant, promotion, castling, draws | 4 | 41 to 46 |
| Tactics, Tricks & Secrets: what pieces are worth, forks, pins, notation | 4 | 47 to 53 |

- **A chapter** is two to five sessions: how many is at 0x47c0b0, its first
  at 0x47c0c8. A book's are at 0x47c0e0. The session being played is at
  0x48a024.
- **The second and third books** stay shut until the one before is
  finished; the King says so (0x413c64).
- **The arrows** at the top go to the session or the chapter before or
  after, and the button between them plays the session again. Escape
  leaves ([controls.md](controls.md#the-games-keys)).

### Questions and showdowns

- **A question** is one of the puzzles of [cdf.md](../formats/cdf.md):
  click the right square, or a piece and then its square (0x4408f0,
  0x441520). 33 of the sessions ask any; how many right answers each wants
  is at 0x47c0f0, some 460 in all.
- **A showdown** is played against the King from a position of its own.
  Once it's won the session waits: the next comes with the arrow *(seen,
  not traced)*. En passant isn't taken in one *(seen, not traced)*.
- **Some games are only shown,** the King moving both sides, and go on
  by themselves *(seen, not traced)*.

### Marks and crowns

Each session keeps the fewest wrong answers it was done with (0x47c160),
-1 until it is. A crown goes by the wrong answers against the right ones
wanted, over all its sessions: 100 × wanted ÷ (wanted + wrong).

| | Crown |
|---|---|
| None wrong | platinum |
| Above 85 | gold |
| Above 50 | silver |
| Otherwise | bronze |

There's one for each book (0x43e910) and for each of six groups of
chapters (0x43e840). A crown is never lost by doing worse. With all three
books at gold or better, the King's award is won (0x4276ae). All of it is
in the player's file ([lcs.md](../formats/lcs.md#the-player)).

## In Reluva

The program does it all. The viewer and `reluva-tool legochess puzzles`
show the questions.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses
  above, and the tutorial played.
- **How it was checked:** every session of the three books played by
  script, in parts by several players, each question answered from the
  puzzles and each showdown won. The second book, with nothing wrong, got
  its platinum crown, and the third, with a few wrong, gold. The King's
  award came at the end of the first book, for a player whose other
  sessions had been marked done by hand.

## Open questions

- What the crowns of the groups of chapters are shown by.
- What the King says hasn't been listened to.

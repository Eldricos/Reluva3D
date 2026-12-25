# Clue: Master Detective: printing

> **Status:** done · **Code:** `src/engines/cluemd/game/printing.cpp`, `src/engines/cluemd/ui/desk.cpp` · **Checked against:** the original's own code, by what it sends to the printer · **Confidence:** confirmed unless marked

## Overview

The Options menu prints two things: an empty sheet for notes by hand, and all
that was said in a game. The game's end asks about the second too. The
original sends them to the printer; Reluva writes text files.

## How it works

Each character goes to the first printer by int 17h (0bf8:0a05), and the first
one that isn't taken ends it, with an alert (0a11:0009). Lines are of 80
characters.

- ***Print Note*** (0a11:0055) is a sheet of 40 lines, the same at any time:
  the suspects, the weapons and the rooms, each under a heading, with five
  boxes to tick after each name, and the right two thirds empty to write in.
  Their order is its own (ds:2f9b, ds:2fa5, ds:2fad), not that of the game's
  lists. Nothing the player has noted is on it.
- ***Print Game*** (0a11:0347) has three columns, for each thing said:

| Line | From the 1st character | From the 25th | From the 51st |
|---|---|---|---|
| 1 | Who said it | The suspect | Who answered first, with their player's name in brackets |
| 2 | Their player's name, in brackets | The room | Who answered second |
| 3 | | The weapon | Who answered third |

  After an accusation there's one word in the second column, and the cards are
  in the third. An empty line follows each. A new page starts after every 15,
  with the headings again. With nothing said, nothing is printed.
- **One mistake:** where fewer than three answered, a space is put where an
  earlier line's text ended, which can be in the middle of a name in this one.
- **The end of the game** (0ad1:0267) asks, after how the murder was done,
  whether to print it, when a computer player solved it too.

## In Reluva

- **Each is a text file** in the folder `printed`, in the game's folder of
  saved games: `Notes.txt` and `Game.txt`. An alert says which.
- **Nothing is written over:** another game goes in `Game 2.txt`, and so on.
  The same one asked for again is the file that's there.
- **No pages,** so the headings come once.
- **Between games,** while the players are chosen, *Print Game* writes the last
  one. With nothing said, an alert says so.
- **By command:** `reluva-tool cluemd printed` prints either, as it would be
  for a saved game.

## Sources and checks

- **Where the facts come from:** `EGACLUE.EXE`, at the addresses given.
- **How it was checked:** its own code, run in an emulator, printed the notes
  and the history of seven saved games, one of them made up with 100 things
  said
  ([prints.py](../../../../tools/cluemd-re/README.md#running-the-code-emu)).
  Every line is the same as Reluva's, but for the original's pages and four
  letters it lost by its mistake.
- **By tests:** `cluemd.unit.printing`, on data made in the tests;
  `cluemd.gamedata.game`, on the game's own.

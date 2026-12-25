# Wheel of Fortune: champions

> **Status:** not started · **Checked against:** a champion won in the running original, and the code · **Confidence:** from the code unless marked

## Overview

The people who have won games, how many, and what they've won in all: the
ten best, kept in [`CLIST.DAT`](../formats/clist.md) from one day to the
next.

## How it works

### Coming back

- As a game starts, the list is read from the file (`0x4460`). If it has
  anyone, each person is asked whether they're on it (`0x373c`).
- They pick their place with Up, Down and Return, or F1 if they aren't
  there (`0x467d`).
- **Being picked takes them off the list,** in memory (`0x47ad`).

### Winning

- **A person who wins** has their visits and winnings added up, and is put
  back in the list by winnings, before any equal to theirs (`0x4818`). The
  list is saved *(confirmed)*. Past ten, the last is dropped; someone who'd
  come after a tenth isn't added, and nothing is saved.
- They're a champion whether or not they win the bonus round: its prize is
  only part of the winnings.

### Not winning

- **A returning champion who loses is gone:** the list is saved without
  them, when another person wins or the computer does (`0x2079`).
- **After a tie** it isn't saved, so they're still there next time.

## In Reluva

Not done yet. The list will be kept in Reluva's own folder for the game,
starting from the copy's own, which is never written to.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
- **How it was checked:** a new champion was won and saved in the original.
  Coming back hasn't been seen.

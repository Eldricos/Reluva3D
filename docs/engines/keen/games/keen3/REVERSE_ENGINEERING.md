# Commander Keen 3: Keen Must Die!: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The game's files:** release 1.31 from a later CD of the five games.
- **The program,** `KEEN3.EXE`, unpacked by `reluva-tool unlzexe` and read for
  its text, and disassembled where it differs from episode 1's.
- **The original running** in DOSBox 0.74: played step by step, and its
  screens and its sound recorded.
- **Published write-ups,** as for
  [episode 1](../keen1/REVERSE_ENGINEERING.md#sources).

## Methods

As for [episode 1](../keen1/REVERSE_ENGINEERING.md#methods).

- **What it does that episode 1 doesn't** was found by matching the two programs
  function by function (`py/carry.py`), read where nothing matched, then written
  anew from notes of the rules, and held to the original in the same two ways.
- **The machine** was tried with Keen put beside it by the harness; **the
  ending** was reached in DOSBox with a copy of level 16 that has an exit
  beside him.
- **The release** was told by the version the program states.

## The tools

Those of [episode 1](../keen1/REVERSE_ENGINEERING.md#the-tools), with the game
id `keen3`.

## Working files not included

- The unpacked program: `reluva-tool unlzexe` makes it from your copy.

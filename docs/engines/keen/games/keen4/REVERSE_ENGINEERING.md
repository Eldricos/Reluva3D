# Commander Keen 4: Secret of the Oracle: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The game's files:** release 1.4 from a later CD of the five games.
- **The program,** `KEEN4E.EXE`, unpacked by `reluva-tool unlzexe` and read for
  its text, and disassembled where it unpacks, sets out text, plays sounds
  and songs, and goes from step to step.
- **The original running** in DOSBox 0.74: played step by step, its demos
  too, and its screens and its sound recorded.
- **Published write-ups,** as for
  [episode 1](../keen1/REVERSE_ENGINEERING.md#sources).

## Methods

As for [episode 1](../keen1/REVERSE_ENGINEERING.md#methods).

- **How the game runs** was tried on the records of its demos
  ([how episodes 4 and 5 run](../../systems/galaxy-steps.md#sources-and-checks)).
- **The release** was told by the version it states as it starts, its
  program's unpacked size, and its ordering pages, which name Apogee
  ([files.md](../../formats/files.md#telling-the-releases-apart)).

## The tools

Those of [episode 1](../keen1/REVERSE_ENGINEERING.md#the-tools), with the game
id `keen4`.

## Working files not included

- The unpacked program: `reluva-tool unlzexe` makes it from your copy.

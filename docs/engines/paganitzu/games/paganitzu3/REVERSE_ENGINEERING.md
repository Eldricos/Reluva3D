# Paganitzu Part 3: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

The same as for
[Part 1](../paganitzu1/REVERSE_ENGINEERING.md#ground-rules).

## Sources

- **The game's files:** 1.02, from a player's folder.
- **Its programs:** `paga3.exe`, `paga3.001` and `paga3.002`, and `paga3.018`,
  its ending, unpacked.
- **The original running,** in DOSBox.
- **Published write-ups,** listed in [PLAN.md](../../PLAN.md#sources).

## Methods

The same as for
[Part 2](../paganitzu2/REVERSE_ENGINEERING.md#methods): what the programs share
with that part's was found first, and only the rest read from the start. The
maps of addresses are in [research/](../../research/README.md). Besides:

- **The ending** was started by itself, with the line of text that the game
  leaves for it, to film it without playing the game first.
- **A way through each room** was searched for by a script, on the engine's own
  rules, with what chance decides taken as a seed gives it.

## The tools

The same as for
[Part 1](../paganitzu1/REVERSE_ENGINEERING.md#the-tools).

## Working files not included

- **The unpacked programs, their disassembly and their statements,** made from
  the player's own copy.
- **The scripts** that make them, the films, and the made-up saved games, which
  start from a player's own.

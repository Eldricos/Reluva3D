# Paganitzu Part 3: testing

## Automated checks

The unit tests and the engine test cover all three parts:
[Part 1's TESTING.md](../paganitzu1/TESTING.md#automated-checks).

## A playthrough by hand

The game can't be played yet. What to check with a copy of the part is
the same as for
[Part 1](../paganitzu1/TESTING.md#a-playthrough-by-hand).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | 1.02 | Linux, in a window (Xvfb) | `reluva-tool detect`; *Add Game...*, listed with its name |
| 25 December 2026 | 1.02 | Linux | Every file against the table of releases; a copy with its rooms file changed is taken for an unknown release |
| 25 December 2026 | 1.02 | Linux | Its 26 rooms against the original's in DOSBox, two of them in CGA too; a message and a story screen; the game-files test |

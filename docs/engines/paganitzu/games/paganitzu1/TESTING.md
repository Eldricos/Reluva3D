# Paganitzu Part 1: testing

## Automated checks

### Unit tests

`tests/engines/paganitzu/unit/`, a file per topic, each a suite
`paganitzu.unit.<topic>`, on data built in the tests (never the game's
files). They cover all three parts:

| Suite | What it checks |
|---|---|
| `paganitzu.unit.detection` | The table of releases; an unknown release; the three parts in one folder; *Verify Game Files* naming a missing file |

### The basic engine test

`paganitzu.engine` (`tests/engines/paganitzu/engine.cpp`), without the
game's files: a made-up folder of each part, recognised, checked and
started, against its record (`data/engine-record.txt`). Starting one says
that it can't be played yet.

### The game-files test

Not yet. It comes with the readers for the game's files
([PLAN.md](../../PLAN.md#phases), phase 2).

### What the automated checks don't cover

A known release's hashes, which only the game's own files match: check
them by hand, as below.

## A playthrough by hand

The game can't be played yet. With a copy of the part:

- [ ] `reluva-tool detect <folder>` names the part and its version.
- [ ] *Add Game...* takes the folder, and the list shows the part's name,
  version and language.
- [ ] *Verify Game Files* passes, and names a file that is taken away or
  cut short.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | 1.01 and 1.02 | Linux, in a window (Xvfb) | `reluva-tool detect`; *Add Game...* on each, listed with its name; the details panel; with 1.01, Start, which says it can't be played yet; with 1.02, *Verify Game Files* |
| 25 December 2026 | 1.01 and 1.02 | Linux | Every file of both against the table of releases |

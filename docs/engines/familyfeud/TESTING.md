# Family Feud: testing

## Automated checks

### Unit tests

`tests/engines/familyfeud/unit/`, a file per topic, each a suite
`familyfeud.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `familyfeud.unit.detection` | Recognising a new copy and a played one, by names in small letters or capitals; not taking another `menu.exe` for the game; Verify Game Files on a whole, a damaged and a short copy |

### The basic engine test

`familyfeud.engine` (`tests/engines/familyfeud/engine.cpp`), without the
game's files: a made-up folder is found, and starting the game says it can't
be played yet, against its record (`data/engine-record.txt`).

### The game-files test

Not yet: it comes with the game itself ([PLAN.md](PLAN.md#phases)).

### What the automated checks don't cover

- **The listed release.** The made-up files can't have its hashes, so only a
  real copy shows that it's recognised by name, and that a damaged picture
  or font is told.

## A playthrough by hand

The game can't be played yet. In the launcher, with a real copy:

- **Add Game…** finds *Family Feud (ShareData, 1987)*, in a folder that's
  been played in and in one without `champs.lst` and `flags.ff`.
- The details panel says *Detection only*, with a generated icon.
- **Verify Game Files** passes; with a question file taken out, and a
  picture cut short, it names both.
- **Play** says the game can't be played yet, and the launcher goes on.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | ShareData, 1987 | Linux, on a virtual screen | The list above, in the launcher, by scripted clicks and screenshots: the played copy, one without the two files play writes, and one with `qs7.ff` taken out and `logo.cut` cut short |

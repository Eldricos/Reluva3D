# TerraGlyph: testing

## Automated checks

### Unit tests

`tests/engines/terraglyph/unit/`, a file per topic, each a suite
`terraglyph.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `terraglyph.unit.detection` | The game found by its files' names as an unknown release, and `Scooby.exe` without `object.ini` (Jinx at the Sphinx's, say) not taken for it |
| `terraglyph.unit.import` | Importing from a copy of the CD, its image, and an install with the CD added: what goes where, what stays behind, and a CD copy without `phantom.cd` taken only as an install |

### The basic engine test

`terraglyph.engine` (`tests/engines/terraglyph/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
Not yet.

### What the automated checks don't cover

The program needs the game's files, so nothing of its play is checked
automatically. The stand-ins it needed are checked by
`common.unit.windows` and `common.unit.windows_more`, and the player
with a folder it can't run by `terraglyph.unit.player`.

## A playthrough by hand

Play it from the launcher, or, with no window, with the developer
tool. Signing in as SCOOBY and choosing *Spooky*:

```bash
build/reluva-tool terraglyph play <import folder> -for 110 -save <folder> -shots <folder> -click 47@250,425 -click 48@105,390 -click 49@70,425 -click 50@70,425 -click 51@70,390 -click 52@475,425 -click 55@580,330 -click 75@100,420
```

The frames should show The Learning Company's logo, TerraGlyph's, the
title, the Guest Book with the name spelt, the choice of how hard, and
then the opening film; the save folder should hold `SCOOBY.sav`
([systems/running.md](systems/running.md#how-far-it-gets)).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English, GSP CD | Linux | `reluva-tool import` on the CD's image, and `reluva-tool detect` on the result: the English release found |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph run` on the import: the logos, the title and the Guest Book shown |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on the import: signed in as SCOOBY, *Spooky* chosen, the opening film shown, `SCOOBY.sav` written |

# Wheel of Fortune: testing

## Automated checks

### Unit tests

`tests/engines/wof/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `wof.unit.detection` | Recognising a made-up copy, only with all six files; Verify Game Files naming what's missing or damaged; nothing offered to import |
| `wof.unit.formats` | Each reader on a program, pictures, puzzles and champions made up in `tests/engines/wof/install.cpp`; a program whose tables aren't where the 1987 release's are refused; damaged files refused by name, or read without harm |
| `wof.unit.screen` | The board, ovals, scores, messages and solving text drawn as told; the hostess's walks and a spin, their ticks and sounds; what she passes left as it was; steps played by the clock |

### The basic engine test

`wof.engine` (`tests/engines/wof/engine.cpp`), without the game's files: a
made-up copy is found and checked, starting it is refused with a reason and
nothing written, and its data viewer goes through every page, all against
its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The 1987 release itself: that its own files are recognised and read, that
one that's damaged is named, and that the screen is as the original draws it.
All need the game.

### Comparing the screen with the original's

With the tools of [tools/wof-re/](../../../tools/wof-re/README.md) set up. It
takes under a minute, and ends with how many screens differ, which should be
none:

```sh
reluva-tool wof font /tmp/font.bin
python3 -I tools/wof-re/screens.py /tmp/wof "$(python3 -I tools/wof-re/wholegame.py)" 400 --font /tmp/font.bin
reluva-tool wof screens "$WOF_GAME" /tmp/wof
```

## A playthrough by hand

- [ ] Add the game's folder: its name, language and details show, with
  *Detection only* and a generated icon (the game has none).
- [ ] Verify Game Files passes; with `WHEELS.DAT` changed in a copy, it's
  named.
- [ ] Starting it says that it can't be played yet, and goes back to the
  launcher.
- [ ] `reluva-viewer <game folder>`: on the Screen page a letter called lights
  up with a ding and the hostess turns it, and Space spins the wheel as she
  claps; on the Wheel page the wedge drawn is the one marked in the list,
  in all three rounds; the tunes sound right; the puzzles read as phrases.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The launcher's three, by an AI tool with a script: the entry was written in `reluva.ini`, not made with **Add Game…** |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | Every page of the data viewer, by an AI tool with a script. The tunes were played, but not heard |
| 2026-12-25 | The 1987 release | Linux | The screen compared with the original's, by an AI tool: ten runs, 11,125 screens, none differing |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The viewer's Screen page: a spin, a letter called and the rest shown, by an AI tool with a script. Not heard |

# Flight Unlimited Demo: testing

## Automated checks

### Unit tests

`tests/engines/windows/unit/`, a file per topic, each a suite
`windows.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `windows.unit.detection` | Each record as a row of detection's table, the launcher's hooks giving what the record says, and files of the demo's names but not its bytes neither detected nor found |
| `windows.unit.host` | Programs made in the test run as a game's: drive C: with its writes in the saves, ending with and without host threads, and the exit list's guard |

### The basic engine test

`windows.engine` (`tests/engines/windows/engine.cpp`), without the
game's files: an install that isn't the demo, not detected, and the
demo started from it refused, saying why, with nothing shown
(`data/engine-record.txt`).

### The game-files test

Not yet: what a run gives depends on the host's time, as the demo keeps
its own, so it has no record to compare yet.

### What the automated checks don't cover

The demo itself running. That's checked by hand, below.

## A playthrough by hand

With the demo's folder (a copy, or with `-writes`):

```bash
build/reluva-tool windows run <folder> 40 /tmp/fu.ppm -every 5 -keys 3:1 -clicks 8:512:600,12:512:600,16:512:600
```

- At 3 seconds, `1` answers the start-up notice. The office follows at
  640×480, then at 1024×768.
- Clicks near the bottom middle take the tour through its stations.
- Escape leaves the tour.
- A click near the right edge (`-clicks …,30:1015:300`) takes the exit:
  two screens of the full game, then "the program ended", with
  `LOGS/PILOT000.LOG` and `PILOTCUR.LOG` in the writes folder.

In the launcher, check that the window closes when the demo is quit,
and that closing the window asks first.

## Last checked

December 2026: the steps above, on the demo's install, headless with
`reluva-tool windows run`, and in the engine with no window (its frames
drawn, the clicks taken, and closing it ending the demo).

# Mysterious Journey II: testing

## Automated checks

### Unit tests

`tests/engines/lithtech/unit/`, a file per topic, each a suite
`lithtech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `lithtech.unit.detection` | Recognising the game's releases, an unknown one, and not another LithTech game |
| `lithtech.unit.host` | The process the game's program runs in: a run's leftovers cleared away and nothing else, the game's folder left alone, and what it says when files are missing or damaged |

### The basic engine test

`lithtech.engine` (`tests/engines/lithtech/engine.cpp`), without the
game's files: a folder with files of the same names is recognised, and
running it says the game can't be played yet. What happens is checked
against its record (`data/engine-record.txt`).

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest: its
name, details, readme and icon, and why Continue Game, pause and the frame
cap aren't offered.

### The game-files test

`tests/engines/lithtech/gamedata.cmake`, for those who have the game
([how such tests work](../../../../DEVELOPMENT.md#engine-tests)). It runs
the game's own program without a window, on the fixed clock, at 640 by 480,
and compares what it printed, the pictures kept and the files saved with
the records in `tests/engines/lithtech/data/gamedata/english-1.01/`:

| Step | What it does |
|---|---|
| `lithtech.gamedata.release` | Which release it is |
| `lithtech.gamedata.play` | A new game from the menu, past the film into the first world; round to the door, which opens; saved, and quit by the menus. Then in another run the save loaded, and a walk from there |
| `lithtech.gamedata.worlds1` to `3` | Each of the 27 worlds started, nine to a step, with its picture at frames 1, 91 and 181 |

```sh
RELUVA_MJ2=/path/to/the/game ctest --test-dir build -R lithtech.gamedata -j3
```

About six minutes on four cores. The moves are in
`tests/engines/lithtech/playthroughs/`. After a change to what's drawn,
look at the pictures (`build/gamedata/lithtech/<step>/shots/`) before
keeping a new record with `RELUVA_GAMEDATA_UPDATE=1`.

### What the automated checks don't cover

- **The release's signatures** without the game's files: they are checked
  by the game-files test.
- **The opening film,** which the test leaves by **Space**.
- **Sound,** and anything past the first door.
- **This game drawn on the GPU.** `common.unit.direct3d8` checks what it
  draws with; its pictures are compared by hand (below).

### Speed

[The plan's third gate](PLAN.md#phases) is measured on an ordinary
computer with a GPU, nothing else running:

```sh
build/reluva-tool lithtech speeds /path/to/the/game
```

It starts each of the 27 worlds at 1024 by 768 and gives the frames a second
from the 60th frame, over at least four seconds; the line before
them names the GPU. They are printed as they come, and not kept: add
`> speeds.txt` for a file. A few minutes. `-idle-gpu` times all but the GPU's work, which tells whether the GPU or
the processor holds a world back; `-no-gpu` draws on the processor. Worlds named after that
are timed alone. `reluva-tool lithtech profile /path/to/the/game` says
where the time goes in three of them, or in those named, on Windows.

## A playthrough by hand

The game can't be played by hand yet, but a run can be steered as it goes,
a step at a time from the standard input
([the steps](systems/running.md#in-reluva)):

```sh
build/reluva-tool lithtech run /path/to/the/game -set screenwidth=640 -set screenheight=480 -save /tmp/mj2/save -shots /tmp/mj2/shots -every 100 -play -
```

This leaves the logos, clicks New Game and lets the whole film play, into
the first world. It takes seven minutes:

```sh
build/reluva-tool lithtech run /path/to/the/game -set screenwidth=640 -set screenheight=480 -save /tmp/mj2/save -shots /tmp/mj2/shots -every 100 -key 60@escape,3 -key 120@escape,3 -key 180@escape,3 -click 300@140,124 -seconds 420
```

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English 1.01 | Linux | An installed copy is recognised (`reluva-tool detect`); the launcher lists it with its icon and details, and says it can't be played when started |
| 31 December 2026 | English 1.01 | Linux | Run by `reluva-tool lithtech run`: the whole film from New Game to the first world; walking, the first door, saving, quitting, loading; the 27 worlds' first pictures looked at |
| 31 December 2026 | English 1.01 | Linux, no GPU: Vulkan's software driver, llvmpipe | The 27 worlds at 1024 by 768 on a fixed clock, frames 1, 46 and 91 drawn on "the GPU" and by the processor: at most 0.7% of a picture's pixels differ, and 4.5% in `NOMAD`, nearly all by one or two levels of 255; the most is 55, on seven pixels or fewer |
| 1 January 2027 | English 1.01 | The same | The same pictures after the drawing was made faster: the processor's as before, to the bit; the GPU's as near to them as before, the most now 64, on four pixels |
| 2 January 2027 | English 1.01 | The same | The same pictures again after more of that: all 162 as before, to the bit |

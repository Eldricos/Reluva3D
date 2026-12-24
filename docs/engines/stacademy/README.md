# The Star Trek: Starfleet Academy engine

The engine is for one game: Interplay's Star Trek: Starfleet Academy for
Windows, a starship simulator with filmed scenes, on five CDs.
Engine id `stacademy`, in `src/engines/stacademy/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Trek: Starfleet Academy | `stacademy` | Interplay, 1997 | Windows | 1.00 (English, five CDs) | Partial: its own program runs, with sound; the first mission won only with its mines moved by altering memory, none by hand yet |

Another release is taken as *unknown release*, by its files' names.

## Where it stands

The game's own program runs in Reluva's
[x86 emulator](../../common/x86/README.md): the films, the menus and
settings, saving and loading, and the first mission's bridge, flight and
fighting, with sound. The CDs change by themselves. That much was seen in
scripted runs. One got to the end of the first mission and the film after it,
but by [altering the program's memory](systems/running.md#sources-and-checks)
to bring the mines to the ship; nobody has played a mission by hand yet, and
there is no network play. The plan is in [PLAN.md](PLAN.md).

## Using it

**Import Game…** with any of the five CDs, a copy of one, its image, or a
folder holding all of these; **Add Another CD…** adds the others. It needs
2.6 GB. **Add Game…** takes only a folder that has the CDs' files too
([systems/game-files.md](systems/game-files.md)).

**Start** plays it. *3D Drawing*, in the game's settings in the launcher,
chooses between its two programs: the one that draws its 3D itself (the
default), and the one that uses Direct3D, shaded more smoothly. The game's own Settings menu has its keys (Keyboard)
and turns on a controller (Controls: *Use Joystick*, then the stick to the
corners and centre as it asks, a button pressed at each). Pause/Break
pauses, if Manual Pause is on in the game's settings in the launcher.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [systems/game-files.md](systems/game-files.md) | The files on the CDs and installed; recognising, importing and checking them |
| [systems/running.md](systems/running.md) | Running the program: its frames, input, sound, CDs, settings and saves |
| [research/](research/README.md) | Working notes: the first survey of the discs and programs |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `stacademy.cpp` | The `MetaEngine` (name, what the launcher is told) and the `Engine` |
| `detection.h`, `.cpp` | Recognising, importing and checking the game's files |
| `host/` | The program in the emulator: `game_process` sets it up and changes its CDs, `player` runs it on a thread and passes frames and input |
| `metadata/` | The game's details for the launcher |
| `tools/` | `reluva-tool stacademy` commands (`reluva-tool help stacademy` lists them) |

## Tests

- `reluva-tests stacademy` runs its unit tests and its engine test
  (`tests/engines/stacademy/`).
- Game-files tests (`RELUVA_STACADEMY`, ctest
  `stacademy.gamedata.release` and `stacademy.gamedata.run`): see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Create Mission:** the game's own battles between chosen ships, outside
  the campaign.

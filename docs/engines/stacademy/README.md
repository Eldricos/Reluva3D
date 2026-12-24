# The Star Trek: Starfleet Academy engine

The engine is for one game: Interplay's Star Trek: Starfleet Academy for
Windows, a starship simulator with filmed scenes, on five CDs.
Engine id `stacademy`, in `src/engines/stacademy/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Trek: Starfleet Academy | `stacademy` | Interplay, 1997 | Windows | 1.00 (English, five CDs) | Partial: its own program runs, with sound; every mission and scene of the story starts, played for some minutes by script, none by hand yet; network play started and fought by script |

Another release is taken as *unknown release*, by its files' names.

## Where it stands

The game's own program runs in Reluva's
[x86 emulator](../../common/x86/README.md): the films, the menus and
settings, saving and loading, and the missions, with sound. The CDs change by
themselves. That much was seen in scripted runs, which started every
mission and every scene of the story and played each mission for some
minutes ([systems/missions.md](systems/missions.md)); nobody has played one
by hand yet, so whether each can be won isn't known. Its commands can be put
on other keys, the mouse and controllers in Game Controls, and Continue Game
goes to a saved game.
Copies on Reluva play each other over a local network, tried by script.
Reluva reads the game's files by itself too, which its data viewer shows. The plan is in
[PLAN.md](PLAN.md).

## Using it

**Import Game…** with any of the five CDs, a copy of one, its image, or a
folder holding all of these; **Add Another CD…** adds the others. It needs
2.6 GB. **Add Game…** takes only a folder that has the CDs' files too
([systems/game-files.md](systems/game-files.md)).

**Start** plays it. *3D Drawing*, in the game's settings in the launcher,
chooses between its two programs: the one that draws its 3D itself (the
default), and the one that uses Direct3D, shaded more smoothly.
**Continue Game** goes to the Save Game page with the latest save loaded.

**Game Controls** has every command of the bridge, for keys, mouse and
controllers ([systems/controls.md](systems/controls.md)). The game's own
Settings menu has most of them too (Keyboard), and can use a controller as a
joystick (Controls: *Use Joystick*, then the stick to the
corners and centre as it asks, a button pressed at each). Pause/Break
pauses, if Manual Pause is on in the game's settings in the launcher.

**Network play:** Network in the game's main menu, then *IPX Network*. The
others play on Reluva too, on the same local network; for any other, give
their addresses in the game's settings in the launcher
([systems/network.md](systems/network.md)). A network game can't be paused.

**Looking at its files:** `reluva-viewer` shows the ships and objects in
3D, the films, pictures, fonts, sounds, and the scripts and other text. Tab
goes from one kind to the next, the arrow keys, Page Up, Page Down, Home and
End from file to file; each page says its other keys. Esc leaves.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [systems/game-files.md](systems/game-files.md) | The files on the CDs and installed; recognising, importing and checking them |
| [systems/running.md](systems/running.md) | Running the program: its frames, input, sound, CDs, settings and saves |
| [systems/missions.md](systems/missions.md) | The story's scenes and missions, the Missions page, and starting anywhere |
| [systems/controls.md](systems/controls.md) | The bridge's commands and keys, and Game Controls |
| [systems/network.md](systems/network.md) | Network play: the kinds of game, what's sent, and playing on Reluva |
| [formats/](formats/dat.md) | The files: [archives](formats/dat.md), [sounds](formats/sounds.md), [masks of films](formats/mra.md), [models](formats/lwo.md), [scenes](formats/lws.md), [palettes](formats/palettes.md), [fonts](formats/fonts.md), [strings](formats/sdb.md), [star systems](formats/sys.md), [scripts](formats/int.md), [keys](formats/kbf.md), [saved games](formats/saves.md), and [ships and screens](formats/definitions.md) |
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
| `formats/` | Readers of the game's files, one for each kind |
| `game/` | `game_files` finds a file wherever it is; `object_model` puts a ship together from its scene and models; `controls` has the commands and key files, `saves` the saved games |
| `host/` | The program in the emulator: `game_process` sets it up and changes its CDs, `program_code` finds and diverts its functions, `player` runs it on a thread and passes frames and input, `command_keys` gives it the launcher's bindings |
| `metadata/` | The game's details for the launcher |
| `pages/` | The data viewer, in `reluva-viewer` |
| `tools/` | `reluva-tool stacademy` commands (`reluva-tool help stacademy` lists them) |

## Tests

- `reluva-tests stacademy` runs its unit tests and its engine test
  (`tests/engines/stacademy/`).
- Game-files tests (`RELUVA_STACADEMY`, ctest `stacademy.gamedata`): see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Channel** (*Subspace* 0 to 9 on the menu, the readme's *sub-space
  frequency*): which of ten IPX sockets a network game is on.
- **Create Mission:** the game's own battles between chosen ships, outside
  the campaign.

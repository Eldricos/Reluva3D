# The Crystal Key: testing

## Automated checks

### Unit tests

`tests/engines/ishell/unit/`, a file per topic, each a suite
`ishell.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `ishell.unit.controls` | The controls, as bound by default and by the player, and while typing |
| `ishell.unit.detection` | Recognising the game's releases |
| `ishell.unit.documents` | Reading the archive and the documents, whole and damaged |
| `ishell.unit.import` | Importing from two CDs, from images, and from an install; what is asked for |
| `ishell.unit.panorama` | Reading a made-up scene, looking around in it, its limits, hot spots and pointers, and how fast it turns |
| `ishell.unit.runtime` | Cookies, regions, tables; conditions, loops and lists; the mouse, clocks, filters and documents inside documents, on made-up titles |
| `ishell.unit.saves` | Listing the saved games, whole and damaged, and when each was made |
| `ishell.unit.translation` | The fields' text a pack translates, written into the documents in its code page, measured, drawn and typed; the saved games' names in it |

QuickTime's files are tested with the shared code, in
`common.unit.quicktime` and `common.unit.audio`.

### The basic engine test

`ishell.engine` (`tests/engines/ishell/engine.cpp`), without the
game's files. It makes a small title with the game's own document names and
runs it in the engine: the logos, a click in the menu, a turn of the view,
a save, quitting, and going on from the save, then the data viewer. What happens is checked
against its record (`data/engine-record.txt`). It also runs *Verify Game
Files* on that install, whole, then with files missing and damaged.

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest: its
details, its controls, Continue Game, pause and the frame cap.

### The game-files test

Point `RELUVA_CRYSTALKEY` at the game as Reluva imported it, with both
CDs' files, or add the game in the launcher. Then run the steps labelled
`gamedata` (`tests/engines/ishell/gamedata.cmake`):

```bash
RELUVA_CRYSTALKEY=/path/to/CrystalKey ctest --test-dir build -L gamedata -R ishell
```

Without the variable or a launcher entry the steps show as skipped.

| Step | What it runs |
|---|---|
| `ishell.gamedata.release` | What the game is (`detect`) |
| `ishell.gamedata.documents` | Every document parsed, what is in them counted (`types`) |
| `ishell.gamedata.media` | Every film, picture, sound and scene decoded, a checksum of each (`media -v`); about two minutes |
| `ishell.gamedata.play` | The whole game played from a new game to its winning ending, by the moves in `playthroughs/`; about five minutes |
| `ishell.gamedata.content` | The game under mod profiles, as the launcher starts it (`content-check`): [mods](systems/content.md) |
| `ishell.gamedata.translation` | A pack exported, again, and checked; the English as its own pack ([translations](systems/translation.md)) |
| `ishell.gamedata.translation-play` | The play step's moves with a made-up pack, and with the English, through the save and restore pages' fields; about ten minutes |

### What the automated checks don't cover

- **How it compares with the original.** Parts of it were compared with a
  recording by hand (below, and [UNCONFIRMED.md](UNCONFIRMED.md)).
- **Sound as heard**, and how turning the view feels.
- **What the route misses:** the losing endings, wrong answers to the
  puzzles, and most pages of the books.

## A playthrough by hand

The moves in `tests/engines/ishell/playthroughs/` win the game; each part
says what it does. In short:

1. **World 1.** The torch and books in the gate house, the five sliders of
   its box, then the key in the gate's panel.
2. **The ship.** The power, the drill and the cut circuit in the cell, then
   `bhejafiji` on the bridge's keypad.
3. **World 2.** The mine, the coin in the pond, the robot, the cable, then
   the key in the gate again.
4. **World 3.** The two locks of round buttons, the clamps, the shuttle.
5. **World 4.** The solar mirrors, the desk, the radio, and the safe, which
   opens to the radio's sound.
6. **The ending.** The imager in World 2, `cbghdedhc` to go back to the
   ship, the imager put in there, the false sun, then the last code,
   `fghi`.

Look for, on the way:

- [ ] Turning the view, by dragging and with a controller, feels right.
- [ ] Films, sounds and the background sound start, end and loop cleanly.
- [ ] Saving with **S** and from the menu; restoring; *Continue Game*.
- [ ] The books' pages turn, and can be read.
- [ ] Each losing ending goes back to the menu.
- [ ] Pause/Break during a film, and while turning.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 23 December 2026 | English 1.1 | Linux | Imported from both CDs' images; every movie decoded |
| 23 December 2026 | English 1.1 | Linux, `reluva-tool ishell play` | The logos, the main menu, the intro, the credits, quitting |
| 23 December 2026 | English 1.1 | Linux, `reluva-tool ishell play` | Every hot spot of the five worlds clicked from its node; the first world walked from the ship to the gate house |
| 23 December 2026 | English 1.1 | Linux, `reluva-tool ishell play` | The whole game, from a new game to the winning ending, saving and restoring on the way |
| 23 December 2026 | English 1.1 | Linux, in a window (Xvfb, no speakers) | The logos, the menu, the intro; a save restored; pausing in the intro and while turning the view: the picture and the turn stop, the sound is silent, and all go on after; closing the window while paused |
| 23 December 2026 | English 1.1 | Linux, without a window | *Continue Game* from three saves; *Verify Game Files*; the same turn of the view at 30, 250 and 1,000 frames a second, within 3 degrees |
| 23 December 2026 | English 1.1 | Linux, against a recording of the original | The main menu's and the intro's colours; the restore and save pages, their dialogs, text and pressed button; the keypad's lit button; one move's swing, wait, dissolve and film; how a drag turns the view, its limits and pointers |
| 29 December 2026 | English 1.1 | Linux, without a window | The content check; the whole game played with a made-up translation and with the English as its own; made-up Cyrillic, Central European and Greek packs checked |

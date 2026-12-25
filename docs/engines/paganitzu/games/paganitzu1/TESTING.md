# Paganitzu Part 1: testing

## Automated checks

### Unit tests

`tests/engines/paganitzu/unit/`, a file per topic, each a suite
`paganitzu.unit.<topic>`, on data built in the tests (never the game's
files). They cover all three parts:

| Suite | What it checks |
|---|---|
| `paganitzu.unit.detection` | The table of releases; what each file of them holds; an unknown release; the three parts in one folder; *Verify Game Files* naming a missing file and a damaged one |
| `paganitzu.unit.pictures` | Memory saved by BASIC; tiles for EGA and CGA; rooms, their tables and each part's tiles; picture libraries; each cut short or damaged |
| `paganitzu.unit.rules` | Part 1's rules on made-up rooms: each thing Al meets, boulders, creatures, points and lives, pads, every room's own event, the codes |
| `paganitzu.unit.saved_games` | Part 1's saved games written and read back, and with each word damaged in turn; the five places |
| `paganitzu.unit.play` | The controls, the speaker's waiting, and the texts out of the program |
| `paganitzu.unit.texts` | Messages; `DRAW` and the font; saved games and high scores; each part's sounds |

### The basic engine test

`paganitzu.engine` (`tests/engines/paganitzu/engine.cpp`), without the
game's files: a made-up folder of each part, recognised, checked and
started, and gone through in the data viewer, against its record
(`data/engine-record.txt`). Part 1 is played there: keys, a boulder, a wall, the
pause, the menu, saving, *Continue Game*, the way out and the room after it, and
a life given up. Starting the others says that they can't be played yet.

### The game-files test

`tests/engines/paganitzu/gamedata.cmake`, once for each part, with a
player's copy:

```bash
RELUVA_PAGANITZU1=/path/to/part1 ctest --test-dir build -R paganitzu1.gamedata
```

`RELUVA_PAGANITZU2` and `RELUVA_PAGANITZU3` are the other parts' folders.

| Step | What it checks |
|---|---|
| `release` | Which release it is |
| `files` | Every numbered file reads, with a checksum of what's in it (`reluva-tool paganitzu files`) |
| `screens` | Every room and message, drawn for EGA and CGA (`reluva-tool paganitzu screens`) |
| `sounds` | Every sound (`reluva-tool paganitzu sounds`) |
| `rooms` | Part 1 only: the same keys played in each of its rooms, by the rules alone (`reluva-tool paganitzu play`) |
| `run` | Part 1 only: the hint, moving, the pause, the menu's pages, saving, *Continue Game*, a code and a life given up, with a checksum of the screen at each (`reluva-tool paganitzu run`) |

Records are kept of 1.01 and 1.02 of Part 1, and 1.02 of Parts 2 and 3.

### Against the original

By scripts that aren't in the repository, with 1.01 running in DOSBox at 8,000
cycles.

**Saved games.** A script makes up a saved game, loads it in the original,
presses keys and saves again. Reluva then plays the same saved game with the
same keys, and has to end with the original's file. As a key can fall on one
half step or the next, each moment is tried. All 815 words of the file are
compared, but for the two that only say how the water was last drawn (808 and
809) and those [the program doesn't use](../../formats/saves.md#layout).

| What was tried | Runs | The same |
|---|---|---|
| Each of the 20 rooms, started again and left alone | 20 | 20 |
| Spiders in corridors, bends, dead ends and the open; trapped ones | 4 | 4 |
| Al against each thing he can meet, boulders, water, spikes beside him and at 3 and 8 rows, the end of a row | 10 | 10 |
| Inscriptions, pads, the wig, the pipe, room 16's walls, room 17's light, room 19's C | 20 | 20 |
| Messages that F6 closes, in rooms 11 and 14 | 3 | 3 |
| Deaths by a spider, a snake, spikes 2 rows below and a wall | 5 | 5 |
| Leaving a room, the shut way out | 3 | 3 |
| Codes | 5 | 5 |

Most were played by the rules alone, with `reluva-tool paganitzu play`. Those
that need the menu, a message or the room before were played by the whole game,
with `reluva-tool paganitzu run`.

Where the original leaves no saved game:

- **After room 20** it writes the score to `PAGA1.TMP`: 16,297 and 17,000 in
  two runs, and Reluva counts the same.
- **After the last life** its screen was compared.
- **Spikes 1 row below** were only watched, as there
  [the original hangs](../../systems/creatures.md#slips-in-the-original).

**Random games.** The rules were first written as a small model, which was
compared with the original in the same way. The model and Reluva then played
9,600 random games of up to 400 half steps, half in the game's rooms and half in
made-up ones, and none differed.

**Films.** DOSBox recorded the original's screen in 17 scenes, and Reluva was
filmed in the same ones: moving, each creature and death, the menu's pages, a
code, a room's end, inscriptions, pads, the wig, the pipe, room 16's walls and
the light. What the original shows is in Reluva's film as well, but for what's
random or falls at another moment: which gem sparkles, where the water is, the
picture over the menu. Scenes of several seconds end within a twentieth of the
original's time.

### What the automated checks don't cover

- A known release's hashes, which only the game's own files match.
- How it sounds, and how it feels to play in a window.
- The text after room 20, and a game played from room 1 to 20.

## A playthrough by hand

With a copy of the part:

- [ ] `reluva-tool detect <folder>` names the part and its version.
- [ ] *Add Game...* takes the folder, and the list shows the part's name,
  version and language.
- [ ] `reluva-viewer <folder>` shows the rooms, the pictures, the messages
  and the sounds.
- [ ] *Verify Game Files* passes, and names a file that is taken away or
  cut short.
- [ ] *Start* opens room 1 with its hint, and Al moves with the arrows and with
  a controller.
- [ ] The rooms from 1 to 20 can be solved, each leading to the next.
- [ ] A spider, a snake, spikes and room 16's wall each kill Al, and Enter
  starts the room again with a life less. After the last life "Game over" shows,
  and a new game starts.
- [ ] F1 opens the menu. A game saved there can be loaded again, there and by
  *Continue Game*.
- [ ] The sounds are heard, and *Sound* in the menu turns them off.
- [ ] A key changed in Game Controls works, in play and in the menu.
- [ ] Pause/Break stops the game with its sound, and it goes on as it was.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | 1.01 and 1.02 | Linux, in a window (Xvfb) | `reluva-tool detect`; *Add Game...* on each, listed with its name; the details panel; with 1.02, *Verify Game Files* |
| 25 December 2026 | 1.01 | Linux, in a window (Xvfb) | Started from the launcher's list: room 1's hint, moving, the menu, saving a game, the pause. By script, not by a person |
| 25 December 2026 | 1.01 and 1.02 | Linux | Every file of both against the table of releases |
| 25 December 2026 | 1.01 | Linux | Its 20 rooms against the original's in DOSBox, two of them in CGA too; a message, the digits and a story screen; the data viewer, in a window (Xvfb) |
| 25 December 2026 | 1.01 and 1.02 | Linux | The game-files test |
| 25 December 2026 | 1.01 | Linux | [Saved games, random games and films](#against-the-original) against the original in DOSBox |

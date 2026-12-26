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
| `paganitzu.unit.part1_rules` | Part 1's rules on made-up rooms: each thing Al meets, boulders, creatures, points and lives, pads, every room's own event, the codes |
| `paganitzu.unit.part2_rules` | The same of Part 2's, with its lava, amulets, burners and levers, crawlers and wraiths, hints and dream |
| `paganitzu.unit.part3_rules` | The same of Part 3's: balls, ooze, one-way passages and statues, worms, shooters, the other world and its devils, the curse; and its saved games |
| `paganitzu.unit.saved_games` | The saved games of Parts 1 and 2 written and read back, and with each word damaged in turn; the five places |
| `paganitzu.unit.play` | The controls, typing and a joystick among them; a key pressed at any moment of a wait; the game's pace on a slow screen; the speaker's waiting; the texts out of the games' programs |
| `paganitzu.unit.texts` | Messages; `DRAW`, the font and its outlines; saved games and high scores; each part's sounds |
| `paganitzu.unit.title` | The texts out of the titles' programs; the table of high scores; the ways a picture appears |

### The basic engine test

`paganitzu.engine` (`tests/engines/paganitzu/engine.cpp`), without the game's
files: a made-up folder of each part, recognised, checked and started, and gone
through in the data viewer, against its record (`data/engine-record.txt`). Part
1 is played there: the logos and the story, the title left alone and each page
of its menu; keys, a boulder, a wall, the pause, the menu, saving, *Continue
Game*, the way out and the room after it, and a life given up; the ending, by
its code, a name typed for the high scores, and out. Part 2 is played in the
same way, with its hint, its amulets, the scene after room 10, the dream and its
own ending. So is Part 3, with its other world and its ending. Most of it is
played once more on CGA.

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
| `rooms` | The same keys played in each of its rooms, by the rules alone (`reluva-tool paganitzu play`) |
| `whole` | All the 20 rooms, played one after another to the end by the rules alone, with the keys in `tests/engines/paganitzu/data/part1-keys.txt` and its likes; in Part 3 also room 13 by way of its other world, with `part3-other-world-keys.txt` |
| `run` | The game with a checksum of its screen and colours at each step (`reluva-tool paganitzu run`): the story, the title and its pages; the hint, moving, the pause, the menu's pages, saving, *Continue Game*, a code and a life given up; *Quit*, a name typed for the high scores, the ending from its start to its end, and the file of scores it leaves; on CGA the story, the title and the ending. [Part 2's](../paganitzu2/TESTING.md#automated-checks) and [Part 3's](../paganitzu3/TESTING.md#automated-checks) have scenes of their own |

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

**Films.** DOSBox recorded the original's screen in 17 scenes of play, and
Reluva was filmed in the same ones: moving, each creature and death, the menu's
pages, a code, a room's end, inscriptions, pads, the wig, the pipe, room 16's
walls and the light. What the original shows is in Reluva's film as well, but
for what's random or falls at another moment: which gem sparkles, where the
water is, the picture over the menu. Scenes of several seconds end within a
twentieth of the original's time.

Five more films are of what's around the game: the logos and the story's first
four pages, the title with its menu and pages, a name being typed, and the whole
ending in two. A script looked for each picture of theirs that stays for 4
frames, a tick of the clock, among Reluva's:

| Film | Pictures | The same | The others |
|---|---|---|---|
| The title and its pages | 194 | 191 | The arrows and the gleam fall at other moments |
| The ending, before the sphere | 517 | 517 | |
| The ending, to the sphere's third message | 851 | 247 | The five stars are elsewhere, or the sphere glows at another moment |
| The ending, from there to its question | 913 | 849 | The same |

Those of the logos, the story and the name were compared where they stand still,
and are the same but for the [name's letters](KNOWN_DIFFERENCES.md#by-choice).

**CGA.** The same scripts filmed each part on CGA: the story, the title and its
pages, a name typed, several rooms, and the ending, with Part 2's scene after
room 10. All that stays on the screen is in Reluva's film, but for what's random
or falls at another moment, and the letters of a name.

**The joystick.** DOSBox's own was moved by a script in Part 1's room 1: Al goes
sideways first where a corner is held, the second button opens the menu, and up
and down move in it.

**The sounds.** DOSBox recorded its sound in 17 scenes of play, and in the
ending and as a name is typed. A script measured each note's pitch and length,
and Reluva's in the same scenes, by the notes it gives the speaker. They're the
same notes, in the same order, and as long, but for those drawn by lot and [how
a sound begins after silence](../../systems/sounds.md#against-dosbox). One was
in the wrong order: a gem's sound came after the fanfare of the life it brought.

**Small things.** What had only been read in the code was tried, each in a
made-up saved game or one of the game's rooms, and Reluva's screen compared with
the film: two arrows held at once, the wig (it fell 10 times in 220 seconds of
walking to and fro), a spider beyond the end of a row, room 19's message (missed
6 times of 8 in the original and 3 of 8 in Reluva, by the moment of the key),
the score going past 999,999, the text on Al's hair, codes 642, 643, 822 and
723, the spikes of room 19, and the title's pages about the game. Three mistakes
of Reluva's came out, since put right:

- Al was drawn again over room 16's wall once it had crushed him.
- The box that counts room 20's points began with 16,000, not 15,000.
- The panel gave the next room's number while a room's points were counted.

**The whole game.** A script searched each room for a way through, by the rules
alone, and wrote it down as keys. With those, Reluva was played from its start:
the logos and the story, skipped, the title, the 20 rooms one after another
without losing a life, the ending, a name typed, the title again and back to
DOS. It scored 51,010, as the rules alone do with the same keys. The original
wasn't played through: its rules were compared as above.

### What the automated checks don't cover

- A known release's hashes, which only the game's own files match.
- How it sounds to a person, and how it feels to play in a window.
- A real controller in the launcher's Game Controls: only made-up ones were
  used.

## A playthrough by hand

With a copy of the part:

- [ ] `reluva-tool detect <folder>` names the part and its version.
- [ ] *Add Game...* takes the folder, and the list shows the part's name,
  version and language.
- [ ] `reluva-viewer <folder>` shows the rooms, the pictures, the messages
  and the sounds.
- [ ] *Verify Game Files* passes, and names a file that is taken away or
  cut short.
- [ ] *Start* shows the logos, the story and the title. Any key turns the
  story's pages, and Esc skips it.
- [ ] The title's menu shows the scores, about the game and how to order it.
  Left alone, it shows the scores and the makers by turns.
- [ ] *Play the game* opens room 1 with its hint, and Al moves with the arrows
  and with a controller.
- [ ] The rooms from 1 to 20 can be solved, each leading to the next.
- [ ] A spider, a snake, spikes and room 16's wall each kill Al, and Enter
  starts the room again with a life less. After the last life "Game over" shows,
  and the title comes back.
- [ ] A score higher than the fifth asks for a name, which is on the title's
  table then, and still is after starting Reluva again.
- [ ] After room 20 the ending plays, with its lightning seen and heard, and
  asks whether to see it again.
- [ ] F1 opens the menu. A game saved there can be loaded again, there and by
  *Continue Game*.
- [ ] The sounds are heard, and *Sound* in the menu turns them off.
- [ ] With *Graphics* set to CGA, the story, the title, a room and the menu show
  in four colours, and can be read.
- [ ] A key changed in Game Controls works, in play and in the menu.
- [ ] Pause/Break stops the game with its sound, and it goes on as it was.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | 1.01 and 1.02 | Linux, in a window (Xvfb) | `reluva-tool detect`; *Add Game...* on each, listed with its name; the details panel; with 1.02, *Verify Game Files* |
| 25 December 2026 | 1.01 | Linux, in a window (Xvfb) | Started from the launcher's list: room 1's hint, moving, the menu, saving a game, the pause. By script, not by a person |
| 25 December 2026 | 1.01 and 1.02 | Linux, in a window (Xvfb) | Started from the launcher's list: the logos, the story, the title and room 1; with 1.01, a saved game restored, *Quit*, a name typed for the high scores, and back to the launcher. By script, not by a person |
| 25 December 2026 | 1.01 and 1.02 | Linux | Every file of both against the table of releases |
| 25 December 2026 | 1.01 | Linux | Its 20 rooms against the original's in DOSBox, two of them in CGA too; a message, the digits and a story screen; the data viewer, in a window (Xvfb) |
| 25 December 2026 | 1.01 and 1.02 | Linux | The game-files test |
| 25 December 2026 | 1.01 | Linux | [Saved games, random games and films](#against-the-original) against the original in DOSBox |
| 25 December 2026 | 1.01 | Linux | [The whole game](#against-the-original), from the title to the ending, by script |
| 25 December 2026 | 1.01 | Linux | On CGA, [films](#against-the-original) of the story, the title, play and the ending against the original in DOSBox; its joystick |
| 26 December 2026 | 1.01 | Linux, in a window (Xvfb) | On CGA, from the launcher: a key added for *Right* and for *Down*, and a mouse button for the menu, each used in play; Pause/Break and losing the focus, which dim the screen till the game goes on; fullscreen and back; a screenshot; the window title's language, version and frame rate; frame caps of 30 and 240; a game saved, *Continue Game*; the time played; *Verify Game Files* and *Locate Game...* with a file taken away, and with it back; a backup. By script, not by a person |
| 26 December 2026 | 1.01 | Linux | [The sounds and small things](#against-the-original) against the original in DOSBox |

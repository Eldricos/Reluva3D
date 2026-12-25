# Mixed-Up Mother Goose: testing

## Automated checks

### Unit tests

`tests/engines/agi/unit/`, a file per topic, each a suite
`agi.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `agi.unit.canvas` | Drawing each kind of a picture's steps: slanted and very long lines, fills, each sort of pen; cels behind and in front of things, over marks on the ground and off the edges; a thing added to a picture with the outline round its feet |
| `agi.unit.code` | Reading a script's code into instructions, and printing them; code that is cut short, has unknown commands or jumps to nowhere |
| `agi.unit.detection` | Recognising an unknown release, leaving another AGI game alone; checking the files of a listed release and of an unknown one, whole, missing and damaged |
| `agi.unit.input` | The queue of what the player did; keys, walking, controllers and the wheel, as bound by default and by the player; every action from a key, a mouse button, the wheel, a controller's button and its stick; typing |
| `agi.unit.interpreter` | Made-up games played from their files: sums and calls, changing rooms, keys and waiting for one, messages, a line typed, how long sounds take and what is heard of them, a figure, and what stops the game |
| `agi.unit.logic` | Reading a script's code and messages, whole and damaged |
| `agi.unit.menus` | Where the menus are, going through them, choosing, and items turned off |
| `agi.unit.picture` | Reading each kind of a picture's steps, points kept inside it, data no step takes; damaged pictures |
| `agi.unit.resources` | Reading the directories and volumes, whole and damaged |
| `agi.unit.save` | Reading each part of a saved game, and writing it again the same; damaged ones, and one of another interpreter's |
| `agi.unit.save_folder` | The twelve places for saved games, written and read; other games' files; copying the original's saves once |
| `agi.unit.saving` | A made-up game saved, changed and loaded back as it was; choosing from the list, a full one, and knowing the game by its name; starting in a saved game; damaged saves |
| `agi.unit.screen` | Showing a picture and its priorities; writing and clearing letters; a message's window, its place and its closing; the text screen; a menu's box |
| `agi.unit.sound` | Reading a sound's notes, whole and damaged |
| `agi.unit.sound_player` | What a sound sends to the chip and to the speaker, each sixtieth of a second: its parts, notes dying away, turned down, stopped; and how long it's heard |
| `agi.unit.stage` | Figures drawn, animated and moved: steps, edges, bumping, marks on the ground, blocks, each kind of motion, and finding a place |
| `agi.unit.text` | Laying out messages: where lines break, and what each code stands for |
| `agi.unit.typed_words` | Finding what was typed among the words, and `said` |
| `agi.unit.view` | Reading a view's cels, as they are and mirrored; damaged views |
| `agi.unit.words_objects` | Reading the word list and the inventory, whole and damaged |

### The basic engine test

`agi.engine` (`tests/engines/agi/engine.cpp`), without the
game's files: a small game made up in code is found and its files checked,
whole and with a volume cut short. Another is played through the engine:
a sound plays, a name is typed, a message closed, the player walked, and
the menu used to quit. One more is saved. With that save in its folder, as
the original leaves them, it's loaded and saved again, and its folder must
stay as it was. Its saved games are listed as the launcher lists them, and
it's started in one, as *Continue Game* does. The last is opened in the data viewer, and each of its pages
looked at. What happens is compared with its record
(`data/engine-record.txt`).

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest: its
details, its name, its icon's file, its controls, and the reasons it gives
for what it can't do yet.

### The game-files test

`tests/engines/agi/gamedata.cmake` runs `reluva-tool` on your own copy, and
compares what it prints with the records in
`data/gamedata/mumg-english-dos-2.915/`. Each record has only a checksum
and a line of counts.

```bash
RELUVA_MUMG="$HOME/Games/Mother Goose" ctest --test-dir build -R agi.gamedata
```

| Step | What it checks |
|---|---|
| `agi.gamedata.release` | The game is found, as the release it is |
| `agi.gamedata.files` | Every script, picture, view, sound, word and item is read to its end, and as what it was read before (`reluva-tool agi check`) |
| `agi.gamedata.drawings` | Every picture, and every view's cels, are drawn as they were before (`reluva-tool agi drawings`): the pictures as compared with the original |
| `agi.gamedata.sounds` | Each sound's length, and what is sent to play it on a Tandy and on a PC's speaker, as when it was [compared with the original](#against-the-original) (`reluva-tool agi sounds`) |
| `agi.gamedata.walk` | The game played from its title through a new child, into another room and back, by `data/walk.moves`: every screen is as it was before, when it was [compared with the original](#against-the-original) |
| `agi.gamedata.saves` | A game saved, loaded in another room and saved again, by `data/saving.moves`; then chosen from the list in another run, and gone on with, by `data/loading.moves`, and in a third that starts in it, by `data/resuming.moves`: every screen and the saved file are as before. The list has the words of the original's `agidata.ovl`, so that file has to be in the folder |
| `agi.gamedata.whole` | A whole game, by `data/whole.moves`: a new child, all twenty things carried, all eighteen rhymes, the ending, and the start of another game: every screen is as before |

After a change that is meant to alter a record, make it again with
`RELUVA_GAMEDATA_UPDATE=1`, and look at the difference.

### Playing from a list of keys

`reluva-tool agi play <game folder> [list or - [seed [tandy or speaker]]]`
plays the game without a window, as fast as it can, and prints each room it comes to. The
list is a file, or typed in with `-`. The same list and seed always give the
same game. A line each:

| Line | What it does |
|---|---|
| `wait N` | Lets *N* ticks go by, a twentieth of a second each |
| `at T` | Waits until tick *T* |
| `room N` | Waits until the child is in room *N*, for a minute at most |
| `key K` | Presses a key: `enter`, `escape`, `backspace`, `space`, or its number |
| `type TEXT` | Types letters |
| `go D` | Holds a direction, 1 to 8, up and on clockwise; 0 lets go |
| `shot FILE` | Writes the screen as a PNG |
| `saves FOLDER` | From here on, games are saved in that folder, and loaded from it. Without it there's nowhere to save |
| `resume N` | As the first moves, after `saves`: starts in saved game *N*, as *Continue Game* does |
| `record FOLDER` | From here on, writes a PNG for each change of the screen, named by its tick |
| `look` | Prints the variables and flags that are set, and the figures drawn |
| `#` | Starts a note |

### Against the original

The original was recorded in DOSBox and compared with Reluva, playing the
same keys with the same seed
([how](REVERSE_ENGINEERING.md#comparing-the-game-as-its-played)). Every
frame that the original showed was looked for among Reluva's of the same
moment:

| What was played | Frames | The same | But for letters' shapes | Between two | Other |
|---|---|---|---|---|---|
| The title, 65 seconds | 771 | 644 | 0 | 127 | 0 |
| Naming a child, the dream, Mother Goose's welcome | 620 | 475 | 40 | 102 | 3 |
| The same again | 681 | 523 | 60 | 91 | 7 |
| Walking to another room and back | 230 | 171 | 0 | 56 | 3 |
| The menus, a slower speed, and the questions before a new game, saving and quitting | 104 | 56 | 18 | 12 | 18 |
| "Yes" to a new game, back to the title | 111 | 99 | 2 | 3 | 7 |
| The 18 rhymes, each from a save made just before it | 4,800 | 4,057 | 0 | 635 | 108 |
| King Cole given his pipe and his bowl, and five who ask or speak | 306 | 270 | 0 | 19 | 17 |
| The last rhyme, the ending, its message, and "yes" to a new game | 1,274 | 1,082 | 0 | 155 | 37 |

- **Between two:** caught while the original was drawing. Each pixel is from
  one or the other of two frames of Reluva's that follow each other.
- **Other:** caught while a window, a menu or a new room was being drawn, or
  with its letters half written.
- Rows 0 and 22 to 24 were left out where only their letters differ. The
  help was compared by eye: its lines are in the same places.
- **The rhymes and the ending** were compared with the PC's own letters put
  in the place of Reluva's, and whole, so that nothing is left out. The
  seconds of the clock fall elsewhere among the cycles in the original
  ([scripts.md](systems/scripts.md#in-reluva)). Each was played with them in
  up to ten places, and the best one counted. Nearly all of the others
  were up for a sixtieth of a second.

**Sounds** were compared by what is sent to play them, and by a recording of
the title's tune ([sound.md](systems/sound.md#sources-and-checks)):

| What was compared | Sixtieths of a second | The same |
|---|---|---|
| All 53 sounds, sent to a Tandy's chip | 37,758 | 37,758 |
| The same, turned down by 3, 9 and 15 | 113,274 | 113,274 |
| All 53 sounds, sent to a PC's speaker | 37,235 | 37,235 |

### What the automated checks don't cover

- **Anything of the real game, without a copy of it.** CI has none, so
  there the game-files test is skipped.
- **A saved game of the original's.** The tests save their own. One was
  loaded, and written again, by hand.
- **The original's own screen.** It's compared by hand, with DOSBox
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#comparing-with-the-original-in-dosbox)).

## A playthrough by hand

With your own copy, check that:

- [ ] *Add Game...* finds it, as "Mixed-Up Mother Goose (English, DOS, AGI
  2.915)".
- [ ] *Verify Game Files* passes; and in a copy with `vol.2` taken out, or
  changed, names `vol.2`.
- [ ] Starting it shows the title. Any key goes on to a name for a new
  child, *Enter* to choosing which child, with the arrows, and *Enter* again
  to the bedroom and the dream.
- [ ] Before the cottage the child walks while an arrow is held, slantwise
  with two, and stops at what is in the way.
- [ ] Off the picture's edge is another room, and going back leads to the
  first.
- [ ] *Esc* opens the menus; *Speed* makes the child slower and faster.
- [ ] The title has music, in several voices; *-* makes it softer and *+*
  louder. With *Sound* set to *PC Speaker* it has one voice.
- [ ] *F1* shows the help, *F2* turns the sound on and off, and says so in
  the top row, and *F9*, "yes" and *Enter* go back to the title.
- [ ] *Alt+Z* asks before it quits; *Esc* goes on, *Enter* goes back to the
  launcher.
- [ ] Something carried to whom it belongs starts the rhyme, and the score
  goes up with the next step.
- [ ] *F5* and *Enter* save the game. Started again, the game lists the
  child, and *Enter* goes on from there, with what was carried and done.
- [ ] *F7* and *Enter* go back to the last save.
- [ ] *Continue Game* starts where the last save was made. *Saved Games...*
  lists each child, with the rhymes done.
- [ ] Going to another window stops the game and its music, and coming back
  goes on with both. So does *Pause/Break*, with *Manual Pause* on.
- [ ] *Alt+Enter* fills the screen and goes back to the window.
- [ ] With all eighteen rhymes, Mother Goose comes for the child, and the
  game ends in the bedroom.
- [ ] A controller's d-pad and stick walk the child, and *Game Controls* can
  change every key.
- [ ] `reluva-viewer` opens it. *Tab* goes through the pictures, views,
  sounds, scripts and words. *Space* on the first page draws a picture step
  by step, and on the third plays a sound.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English, DOS | Linux, in a window (Xvfb) | *Add Game...*; its details; *Verify Game Files* on the whole game, without `vol.2`, and with `vol.2` cut short; starting it says why it can't be played |
| 25 December 2026 | English, DOS | Linux, `reluva-tool` | `detect`; `agi resources`: 73 logics, 49 pictures, 100 views and 53 sounds, all whole |
| 25 December 2026 | English, DOS | Linux, `reluva-tool` | `agi check`: everything read to its end, 0 damaged; the cels of 4 views as pictures; `agi save` on a saved game of the original's |
| 25 December 2026 | English, DOS | Linux, `reluva-viewer` (Xvfb) | Every page of the data viewer |
| 25 December 2026 | English, DOS | Linux, against DOSBox 0.74-3 | All 49 pictures, their colours and priorities, the same pixel for pixel; cels added to them, made-up pictures, and messages ([drawing.md](systems/drawing.md#sources-and-checks), [text.md](systems/text.md#sources-and-checks)) |
| 25 December 2026 | English, DOS | Linux, in a window (Xvfb) | Played from the launcher's list: the title, a name, choosing a child, the welcome, the menus, walking, the help, and quitting |
| 25 December 2026 | English, DOS | Linux, against DOSBox 0.74-3 | The game as it's played ([Against the original](#against-the-original)) |
| 25 December 2026 | English, DOS | Linux, `reluva-tool agi play` | 100 games of keys at random, 1,000 to 1,500 steps each, 40 of them with the compiler's address and undefined-behaviour checks: 42 rooms, and nothing stopped the game |
| 25 December 2026 | English, DOS | Linux, `reluva-tool`, against the original's own code and DOSBox 0.74-3 | Every sound, on a Tandy and on a PC's speaker ([Against the original](#against-the-original)) |
| 25 December 2026 | English, DOS | Linux, `reluva-tool agi play` | Nine whole games, each with another seed, to the ending; 56 games of keys at random with saving and loading among them, 16 of them, and 2,400 damaged saves, with the compiler's address and undefined-behaviour checks |
| 25 December 2026 | English, DOS | Linux, against DOSBox 0.74-3 | Every rhyme, the ending, and saves loaded in both ([Against the original](#against-the-original)) |
| 25 December 2026 | English, DOS | Linux, in a window (Xvfb), its sound recorded | The title's tune on both devices, turned down, stopped by a key; and a sound in the data viewer |
| 25 December 2026 | English, DOS | Linux, in a window (Xvfb) | The launcher: *Continue Game* and *Saved Games...*, from the original's save in the game's folder and from Reluva's; saving over it and going back to the launcher; the generated icon; the details, with their reasons; the settings' tabs; *Game Controls*, all 18 actions, and the *Live Action Preview*; walking and saving by mouse buttons and the wheel; the language in the window's title; *F12*; play statistics; *Verify Game Files* with `vol.1` taken away and put back; *Locate Game...* in the place of *Start* without it, or without the folder |
| 25 December 2026 | English, DOS | Linux, in a window (Xvfb), its sound recorded | Pausing with *Pause/Break* at the title, with an arrow held, and with a window open: nothing moves, keys pressed meanwhile do nothing, and the tune goes on from where it stopped; closing the window, and *Ctrl+F5*, while paused; pausing when another window is in use. Not checked: full screen, and a real controller |
| 25 December 2026 | English, DOS | Linux, `reluva-tool agi play` | 500 damaged saves started in, as *Continue Game* does, with the compiler's address and undefined-behaviour checks: each was played on with or ended in an error that says what is wrong, and none crashed or hung |

# Tile Puzzle: testing

## Automated checks

### Unit tests

`tests/engines/tilepuzzle/unit/`, a file per topic, each a suite
`tilepuzzle.unit.<topic>`, on levels drawn in the tests:

| Suite | What it checks |
|---|---|
| `tilepuzzle.unit.rules` | Each rule on [rules.md](systems/rules.md), in a small level of its own |
| `tilepuzzle.unit.formats` | Levels, games, tiles, progress and games left unfinished written and read back, *Continue Game*, the colours' symbols, what's said of files with mistakes, damaged files, finding and verifying a game |
| `tilepuzzle.unit.packed_game` | A game packed into one file and opened again: what goes along, zips made by other programs, and files that are damaged or meant to do harm |
| `tilepuzzle.unit.audio` | A game's tunes and its own sounds: which play, which are refused, and that one worked on is read again |
| `tilepuzzle.unit.chapters` | A game's chapters: their file, when each opens, where a player goes next, the editor's list of the game, and a hub made from it |
| `tilepuzzle.unit.stories` | Stories: their files and pictures, what a game does without one, how the text is broken into rows, and writing one |
| `tilepuzzle.unit.screens` | Single screens: leaving a level and coming back, lives, the map, which row the lists start on, pages passed over, walking a hub into its levels and back, and what the editor's list, forms, questions and tile painter do to a game |
| `tilepuzzle.unit.editing` | The editor's changes to a level, undoing them, pieces turned, mirrored, kept and read back, the game's pictures drawn and saved, and what it finds wrong with a level |
| `tilepuzzle.unit.solutions` | Recorded solutions, going back a move at a time, replays, playing on from a place in one, where a change breaks a solution, medals, the solver, and that every level of the starter game can be beaten, every chapter opened, and its tunes, stories and pictures read |

### The basic engine test

`tilepuzzle.engine` (`tests/engines/tilepuzzle/engine.cpp`) makes a new game,
draws a level in the editor with the mouse, beats it there, saves it, and
plays it from the title, by the keys and clicks a person would use. It makes a
game of two chapters as well, and opens the second by playing, writes stories
and has them told, adds levels and takes them off, draws a tile, and makes a hub
and plays through it. The pictures on the way
and the files at the end are compared with its record
(`data/engine-record.txt`).

### The game-files test

None: there are no original files. The starter game is checked by
`tilepuzzle.unit.solutions`.

### What the automated checks don't cover

- How it feels to play: the pace, the controls, whether the levels are fun.
- How the music and the sound effects sound.
- A controller.

## A playthrough by hand

1. In the launcher, use *Create Game...* and start from *The Sunken Temple*;
   start the copy.
2. Look around the hub: the gates to the east and the south are shut. Go west,
   and in by the first door. Play *First Steps*, whose
   story is told first, to its end. Walk with the arrows, then with W A S D;
   stand on the sign; pause and restart from the menu. Drown, and hold
   *Rewind*.
3. Leave, start again: its story isn't told by itself any more, but can be read
   from its card. The level's door is green and has its medal,
   and the player stands in it. Play it again: watch the best run, then race it.
4. Leave a level halfway with *Menu*, close the program, and use *Continue Game*:
   it's where it was, and *Rewind* still works. Look at the map (M).
5. Beat three levels: the gate to the east opens. *The Temple* is still
   shut, but the editor opens it
   (F3) and plays it (F5): walk to each side. The view follows, and stops at
   the level's edges.
6. Make a game with *Create Game...* in the launcher, and start it. In the
   editor, make a new level (F3, N), draw a room, put in a creature
   and turn it, undo and redo, and copy a piece of it. Let F8 look for a
   solution, in this level and in *The Lower Halls*.
7. Play it with F5 and win: the line at the bottom says that it can be
   beaten. Watch it with F7. Change something in the way: it says at which
   move the solution goes wrong, and F7 shows it. Press P there, play on around it and win: that's the
   solution now. F4 lists what else is wrong.
8. Press Escape without saving: it asks first. Close the window instead: so
   does that.
9. Put a tune in the game's folder and pick it, for the game (F3, Enter on its
   title) and for the level (F2): each is heard as it's picked, and then in
   its place. Put a `gem.wav` in `sounds/`, and pick up a gem.
10. Make a hub (F3, Enter on its line), move a door, and walk around in it
    with F5. Save, and play the game through it.
11. Press F9 with the wall picked, draw on it, and save: the level is drawn with
    it. Change `tiles.png` in a paint program, and go back to the window.
12. With a controller, play a level from the title to its end.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 24 December 2026 | The starter game | Linux, without a display | The title, the list of levels, playing, pausing, and the editor with each of its dialogs, in pictures taken by a script |
| 25 December 2026 | The starter game | Linux, without a display | The new pieces, signs, going back, medals, watching and racing the best run, and *The Lower Halls*, in pictures taken by a script |
| 25 December 2026 | The starter game, a new game | Linux, on a virtual display | *Create Game...* in the launcher, starting the new game and opening its editor; and, in pictures taken by a script, the list of problems, watching a solution and one that breaks, and F8's three endings |
| 25 December 2026 | The starter game | Linux, on a virtual display, without sound | From the launcher: the chapters, the story before *First Steps* and into the level; in the editor, the list of the whole game, and a story changed, seen told and saved. In pictures taken by a script, the card as a chapter opens |
| 25 December 2026 | The starter game | Linux, without a display | The map at each of its sizes, a level left and gone on with, and the symbols in the game and the editor, in pictures taken by a script |
| 25 December 2026 | A new game | Linux, without a display | Pieces kept, turned, mirrored and put into another level, in pictures taken by a script |
| 26 December 2026 | The starter game, new games | Linux, without a display | The tile painter, and the starter game's hub with none and with four levels beaten; a hub made in the editor, in pictures taken by a script |
| 30 December 2026 | A new game | Linux, without a display | A broken solution played on from where it fails, and won, in pictures taken by a script |
| 31 December 2026 | The starter game | Linux, without a display | *Trial by Fire*: the fires, the jets off and lit, burning, and the boots in the status bar; and the new tiles in the editor, in pictures taken by a script |
| 31 December 2026 | The starter game | Linux, without a display | *Hold Still*: a mine set off, the traps set and open, and what they hold; and the tile painter with its seventh row, in pictures taken by a script |
| 31 December 2026 | The starter game | Linux, without a display | *What Walls Hide*: its hidden walls before and after they're found, digging, and the hub's six doors to The Deep; and the editor's palette, in pictures taken by a script |
| 31 December 2026 | The starter game | Linux, without a display | *The Temple*: its gem gates shut, counting down and open; and the editor asking for a gate's gems, in pictures taken by a script |
| 31 December 2026 | The starter game | Linux, without a display | *By Lantern Light*: the dark with and without the lantern, torches, eyes, the brazier lit, and its map before and after; treasures on the cards and in the status bar; and the hub's door to *The Temple*, in pictures taken by a script |
| 31 December 2026 | The starter game | Linux, on a virtual display | *Create Game...* starting from *The Sunken Temple*, and the copy in the library; and, in pictures taken by a script, *Black Ice*, the ice corners in the editor and the tile painter with its eighth row |
| 31 December 2026 | The starter game | Linux, without a display | *The Watchers*: statues, their darts and a snake looking up, in play and in the editor; and the hub's new door, in pictures taken by a script |
| 31 December 2026 | The starter game | Linux, without a display | *The Toll*: the thief, boulders on goal squares and off them, and the count of them in the status bar and on the map; and the hub's new door, in pictures taken by a script |
| 1 January 2027 | The starter game | Linux, without a display | *In Good Order*, *Waterworks* and *Hall of Mirrors*: levers, running water, beams and mirrors, in play and in the editor; the larger palette and tile painter; and the hub's new doors, in pictures taken by a script |
| 1 January 2027 | A game of the tests | Linux, without a display | [Lives](systems/play.md#lives): the cards on losing one and the last, and in the status bar of a level and the hub, in pictures taken by a script |
| 1 January 2027 | The starter game | Linux, on a virtual display | *Open Game File...* with the starter game packed, a script answering for the system's file dialog, and the game in the library; and, in pictures taken by a script, packing one from F3 |
| 1 January 2027 | The starter game | Linux, without a display | *The Quarry* and *Paper Walls*: both boulder makers, and the thin walls around spiders and on the ice; and the hub's new doors, in pictures taken by a script |
| 1 January 2027 | The starter game | Linux, without a display | *Sharp Walls*: the spears out, stopped by the boulder and in step with their colours; and the tile painter's eleventh row, in pictures taken by a script |

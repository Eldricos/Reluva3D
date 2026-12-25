# Mixed-Up Mother Goose: saving and loading

> **Status:** done · **Code:** `src/engines/agi/game/saving.cpp`, `src/engines/agi/game/save_folder.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

Each child has a saved game of their own, known by the child's name. There's
room for twelve, `MGSG.1` to `MGSG.12`. What is in one is in
[save.md](../formats/save.md).

## How it works

### When the scripts save and load

- **At the start,** a key at the title leads to logic 103, which loads a
  game (`restore.game`): a list asks whose. After *Esc*, a new child is
  named and chosen.
- **A new child's game** is saved by logic 132, once the dream is over.
- **F5 and F7,** or *Put away my game* and *Begin where I left off* in the
  menu, first ask to press *Enter*. Then logic 0 saves or loads
  (`0x2751`, `0x2510`).

### Which game

`set.simple` gives the interpreter the player's name, of up to 30 letters
(`0x2724`). This game gives it string 6, the child's name. A game that gives
none has other questions, of disks and descriptions, which this one never
shows *(from the code)*.

The name is enough to know the game by, but for the first time
(`0x8739`):

- **The first time** anything is saved or loaded in a run, there's a list to
  choose from. The game chosen for loading gives the player's name from then
  on.
- **To save after that,** the game of that name is written over. If there's
  none, the first free place is taken. Without one, the list asks which game
  to write over.
- **To load after that,** the game of that name is loaded. If there's none,
  nothing happens.

A file counts if what it says the game calls itself is right (`0x8ac4`).

### The list

A window as for any message ([text.md](text.md#windows)), 34 letters wide:
the interpreter's own words, and from the sixth line on the names, a line
each, with ` - ` before them. For saving, all twelve places have a line.

An arrow points at one, at first the one whose file was written last. The up
and down arrows move it, going round. *Enter* chooses, and *Esc* chooses
none.

### Saving

The sound stops, and the clock and the cycles stand still until it's over.
The interpreter's memory is written out as it is.

### Loading

After reading the file, the interpreter (`0x2678`):

1. sets variables 20 and 26 for the computer it's on, and 22 and flag 11 for
   its sound;
2. takes every figure off, and lets go of all that is loaded;
3. does again what the scripts had loaded, drawn, added to the picture and
   let go of, in the same order (`0x6741`). That is why a save has a list of
   it. The list starts anew with each room, and isn't added to while flag 7
   is set (`0x6fd6`);
4. gives the figures back their views, and draws those that were drawn;
5. sets flag 12, for the scripts to know.

The scripts then start again from the top of logic 0, without a new cycle.

## In Reluva

`Interpreter::saveGame` and `restoreGame` do it, and `SaveFolder` is where
the files are.

- **The files** are the original's own: each can load the other's. They are
  in the player's saves folder. The first time, any saves in the game's own
  folder are copied there. Nothing is ever written to that one.
- **A file is replaced whole:** the new one is written beside the old, and
  then takes its place.
- **The words of the list** are read from the interpreter's `agidata.ovl`,
  when it's the one of version 2.915. Without it Reluva has words of its
  own (`own_texts.cpp`). They are the same for the question before quitting.
- **Continue Game** starts in a saved game (`Interpreter::goOnWith`). The
  first cycle goes by first, as in it logic 0 makes the menus, which aren't
  in a save, and says what the game calls itself. Then the game is loaded as
  if it had been chosen from the list at the start. One that can't be loaded
  ends in an error, not a new game.
- **What a damaged file says** isn't trusted. What can't be so is taken for
  damage, and the rest stops the game with a message if it asks for what
  isn't there.
- Where it differs otherwise is in
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given; logics 0,
  103 and 132.
- **How it was checked** (DOSBox 0.74-3, December 2026):
  - `MGSG.1`, the save that came with this copy, was loaded in both, and 25
    more made by Reluva. The frames that followed were the same
    ([TESTING.md](../TESTING.md#against-the-original)).
  - The original loaded a game saved by Reluva, and went on from it the same.
  - The list has its window, names and arrow in the same places.
  - `MGSG.1`, read and written again, has the same length, and differs only
    in what means nothing ([save.md](../formats/save.md#in-reluva)).
- 2,400 saves with bytes changed at random, or cut short, were loaded and
  gone on with, with the compiler's address and undefined-behaviour checks.
  None broke Reluva: each was played on or refused with a message.
- Four saved games gone on with by *Continue Game* and from the list came to
  the same screens and the same variables, but for the clock's.
- `agi.unit.save`, `agi.unit.save_folder`, `agi.unit.saving`, `agi.engine`;
  and `agi.gamedata.saves` with the game's files.

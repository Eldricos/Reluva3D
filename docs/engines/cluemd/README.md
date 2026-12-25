# The Clue: Master Detective engine

Plays the DOS game of 1989, rewritten, from the player's copy: people at one
computer, computer players, or both. It's for this one game. Engine id
`cluemd`, in `src/engines/cluemd/`.

It isn't [Clue: Murder at Boddy Mansion](../clue/README.md), the Windows game
of 1998, which has an engine of its own.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Clue: Master Detective | `cluemd` | Virgin Mastertronic (Leisure Genius), 1989 | DOS | English | Playable by 3 to 10 people and computer players, with saved games |

Another release for DOS is taken as *unknown release*, by its files' names.
The Amiga, Atari ST, Apple II and Commodore 64 versions are other programs,
which this doesn't run.

## Where it stands

- The game is found by *Add Game...*, with its details.
- *Verify Game Files* checks every file Reluva needs of it.
- `reluva-viewer` shows everything read from them: the screens, the cards,
  the figures, the font, the text and the board.
- It starts: the title, the two scenes in the study, the four menus, and
  the choice of who plays which suspect.
- 3 to 10 can play it to the end, people or computer players: the dice and
  the way across the board, the rooms and the secret passages, suggesting, snooping, accusing,
  the notes and the cards, and how the murder was done
  ([playing.md](systems/playing.md)).
- The computer players play as the original's do, draw for draw
  ([computers.md](systems/computers.md)).
- A game can be saved and gone on with, from the File menu or by *Continue
  Game* in the launcher. The original can load Reluva's saved games, and
  Reluva its ([saves.md](formats/saves.md)).
- *Print Note* and *Print Game* write text files
  ([printing.md](systems/printing.md)).
- The computer's bell, the only sound there is, rings when something that
  can't be chosen is clicked.
- It can look as it did on EGA, or on CGA
  ([interface.md](systems/interface.md#cga)), and is as tall as a monitor of
  the time showed it.
- Everything in its [plan](PLAN.md) is done. What nobody has tried yet, such
  as a real controller: [TESTING.md](TESTING.md#last-checked).

## Using it

**Add Game…** with the folder holding `EGACLUE.EXE`: the one the game was
installed to (`\CLUE`), or the floppies' files copied into one folder.

- **No importing:** the floppies' own installer only copies every file to
  one folder, so there's nothing to unpack.
- **From two floppies,** copy both into the same folder.
- **Its icon** is one the launcher draws: DOS programs have none.
- **The mouse** does everything, but for typing names. A press, Enter or
  Escape cuts each scene of the opening, a walk into a room and the ending
  short.
- **To play:** choose who plays by clicks under each suspect's card, a person
  or *Comp 1* to *3*, then *[ Start ]*. Click each step of the way, then the dice to walk it. The Play
  menu has the notes, the cards and *Accuse*.
- **To save:** File → Save Game. To have more than one, click the name, rub it
  out with Backspace and type another. One from the original, copied into the
  game's folder under Reluva's saved games, is listed with the rest.
- **To print:** Options → Print Note, or Print Game. The files are in `printed`,
  in the folder that *Open Save Folder* opens.
- **Graphics,** in the game's options: EGA's 16 colours, or the game's other
  pictures, for CGA's four.
- **Picture Shape,** there too: 4 by 3, as the monitors of 1989 were, or with
  square pixels.
- **Random Numbers,** there too: Reluva's own, or the original's,
  which give the same few games again and again.
- **Computer Players' Levels,** there too: *Comp 1* to *3* play all alike, as in
  the original, or differently
  ([computers.md](systems/computers.md#the-levels)).
- **Game Controls,** in the launcher: any key, button or controller for the
  pointer, and for *Show Notes*, *Show Cards*, *Accuse*, *Save Game* and
  *Load Game* without their menus. A controller's upper and left face
  buttons show the notes and the cards to start with.
- **To pause:** Pause/Break, anywhere in the game, with *Manual Pause* on in its
  settings in the launcher.
- **To see its files,** run `reluva-viewer` on the folder. Tab goes to the
  next page, Escape leaves, and each page lists its own keys.
- **No manual** came with the copy looked at, so none is offered.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/files.md](formats/files.md) | What each file is, and how the game is recognised |
| [formats/pictures.md](formats/pictures.md) | The screens, the cards, the figures and the font |
| [formats/program-data.md](formats/program-data.md) | The text, the board and the pointers, in the program |
| [formats/saves.md](formats/saves.md) | The saved game |
| [systems/interface.md](systems/interface.md) | The opening, the menus, the alerts and the choice of players |
| [systems/playing.md](systems/playing.md) | The rules, the turns and their screens |
| [systems/computers.md](systems/computers.md) | The computer players: what they work out, and what they do |
| [systems/printing.md](systems/printing.md) | What *Print Note* and *Print Game* print |
| [research/](research/README.md) | Working notes: the programs, by address |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `cluemd.cpp` | The `MetaEngine`, and the `Engine` |
| `detection.cpp` | Recognising the game, and checking its files |
| `formats/` | Reading the pictures, the font, the text, the board and the pointers |
| `game/` | The game from start to end: its rules, its random numbers, its players, what the computer's know and do, and its files, loaded from its folder |
| `render/` | The screen, and drawing on it |
| `ui/` | The pointer and input, the menus and their commands in Game Controls, the alerts, and every screen of the game |
| `pages/` | The data viewer's pages |
| `metadata/` | What the launcher says of the game |
| `tools/` | `reluva-tool cluemd` commands (`reluva-tool help cluemd` lists them) |

## Tests

- `reluva-tests cluemd` runs its unit tests and its engine test
  (`tests/engines/cluemd/`).
- `cluemd.gamedata` checks the game's own files.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

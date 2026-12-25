# Clue: Master Detective: testing

## Automated checks

### Unit tests

`tests/engines/cluemd/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `cluemd.unit.canvas` | Letters, frames and boxes in the screen's cells, and off its edges; EGA's colours turned into CGA's |
| `cluemd.unit.computers` | The computer players on a small board: what follows from what they know, what they learn from suggestions with none, some or three answers, where they go, what they suggest at both kinds of levels, snooping, and what they say |
| `cluemd.unit.detection` | Recognising a made-up install, its names in either case; that no other engine takes its folder, nor it the 1998 Clue's; and Verify Game Files naming what's missing, damaged or cut short |
| `cluemd.unit.match` | The rules without a screen: both kinds of random numbers, a deal the same as the original's, every card dealt once, the way across a small board, who can answer, and whose turn is next |
| `cluemd.unit.pictures` | The screens, the cards, the figures with each suspect's colours, and the font, for EGA and CGA; files too short, and lines too long |
| `cluemd.unit.program_data` | The text, the menus, the board, its small pictures and the pointers found in a made-up program, EGA's and CGA's; and programs with a wrong byte, refused or read but never crashing |
| `cluemd.unit.saves` | A saved game's layout, there and back, and with each byte changed: refused or read, but never crashing; names, the folder and what else may be in it; the box to choose from; and each part of a turn gone on with |
| `cluemd.unit.screens` | The alerts, their layout and every way to answer them; the menus and what each command does, by its own key too; the pointer; the button held as the window loses the focus; players chosen and names typed, with keys bound to the pointer too; and waits that take as long at 100, 60 and 30 pictures a second |
| `cluemd.unit.turns` | Turns on the screen: moving, suggesting, replying by hand, nobody answering, snooping, accusing rightly and wrongly, the notes and the cards, by keys of their own too, stopping behind somebody, computer players' turns between people's, and the dice on CGA |

### The basic engine test

`cluemd.engine` (`tests/engines/cluemd/engine.cpp`), without the game's
files: a made-up install is found and played by mouse and keyboard, from the
title to *Quit*, against its record (`data/engine-record.txt`). Then a game is
played to its solution, by the original's random numbers, another between
computer players for some turns, and the start of one on CGA. One is saved, and gone on with as the
launcher's *Continue Game* does. Every page of the
data viewer is shown too, with keys and clicks.

### The game-files test

```sh
RELUVA_CLUEMD=/path/to/clue ctest --test-dir build -R '^cluemd\.gamedata' --output-on-failure
```

| Step | What it does |
|---|---|
| `release` | Recognises the release, and checks every file Reluva needs |
| `data` | Reads every picture for EGA and CGA, the font, the pointers, the board's small pictures, the text and the board, and compares their checksums |
| `play` | Goes from the title to the choice of players and to *Quit*, and compares a picture of each scene, menu and alert |
| `game` | Plays a game for three people to its end, by the original's random numbers, and compares 28 pictures of it |
| `cga` | Plays the start of a game with the CGA pictures, and compares 10 pictures of it |
| `saves` | Saves the game above twice on its way, compares the files, and goes on with one after a new start and then the other |
| `computers` | Plays four games between computer players, by the original's random numbers, and compares all that's said and known in them; and pictures of a fifth, to its end |
| `viewer` | Draws each of the data viewer's pages |

### What the automated checks don't cover

- The windows: how the game's entry, icon and details look in the launcher,
  how its settings and Game Controls do there, and how the game and the
  viewer's pages do on a screen.
- A real controller.

### Against the original

`reluva-tool cluemd play` takes moves, clicks and keys, and keeps pictures of
the screen. The same are sent to the game in DOSBox
([how it was set](REVERSE_ENGINEERING.md#methods)), and the pictures compared
pixel by pixel. For instance:

```sh
reluva-tool cluemd play /path/to/clue shots wait:16500 click:90,3 move:90,28 shot:file-menu
```

`set:random_numbers=original set:seed=7`, before the steps, gives the deals
and the dice of the original started at 7 hundredths of a second.

[deal.py and computers.py](../../../tools/cluemd-re/README.md#running-the-code-emu)
compare Reluva's deals, and whole games between computer players, with those
of the original's own code.

`reluva-tool cluemd games` plays as many games between computer players as
asked, by either random numbers, and counts who won and how long they took:

```sh
reluva-tool cluemd games /path/to/clue 1000 1113330000 fast levels
```

## A playthrough by hand

- [ ] Add the game's folder: its name, icon and details show, and no other
      game is offered for it.
- [ ] Verify Game Files says that nothing is wrong.
- [ ] Rename `CARDS.EGA`: Verify Game Files names it.
- [ ] Move the folder elsewhere: the game's entry is grey, and *Locate Game*
      brings it back with its settings.
- [ ] Open the folder in `reluva-viewer`: Tab goes through six pages, and
      each does what its bottom line says. A click on the Board page chooses
      the place there.
- [ ] Play it: the title, the study, the dark, the study again, each cut
      short by a click.
- [ ] Open each menu and choose from it. Options → Pointer changes the
      glass for an arrow.
- [ ] Choose three players, and type a name with a space and a capital in it.
- [ ] Play a game with two others, or for them: each turn starts with an
      alert, and shows only that player's cards and notes.
- [ ] Walk into a room, through a secret passage too, and see the suspect walk
      in; then the same with Options → Fast Game, without the walk.
- [ ] Suggest, and look at the cards shown; snoop; turn *Auto Reply* off, and
      choose which card to show.
- [ ] Accuse wrongly, then with another player rightly, and see how it was
      done. (With *Random Numbers* set to the original's, play until the
      notes tell.)
- [ ] Play a game with two computer players: they roll, walk, suggest and say
      who passed a card, each alert waits for you, and the Play menu is
      grey until your turn. Options → Comments stops their remarks.
- [ ] Play one until a computer player accuses: it shows how it was done.
- [ ] Save a game under a name of your own and quit. *Continue Game* lists it,
      and goes on just where it was. Load another from the File menu.
- [ ] Set *Graphics* to CGA in the launcher: the game has four colours, from the
      title on.
- [ ] In a window of 4 by 3 the picture fills it. Set *Picture Shape* to square
      pixels in the launcher: it has borders above and below.
- [ ] File → Quit goes back to the launcher, which then shows when and how long
      the game was played.
- [ ] Switch to another window during the title: it's paused until you're
      back.
- [ ] Turn *Manual Pause* on in the launcher. Pause/Break stops a walk halfway,
      and again lets it go on from there. Hold the button on a menu's title,
      pause, let go: no menu opens. Paused, the window can be closed.
- [ ] Give *Show Notes* a key in Game Controls, *Accuse* another, and *Save Game* a
      mouse button or the wheel. Each works on the board, and does nothing
      while the Play menu is grey, or over an alert.
- [ ] Set *Maximum FPS* to 30, then to none: a walk into a room takes as long.
- [ ] *Reset Settings*: every option of the game's is as it was at first.
- [ ] With a controller: move the pointer, open a menu, choose a name to type
      and leave it, see the notes and the cards, all without the mouse and
      the keyboard.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English | Linux, on a virtual screen | The game's entry, already in the launcher's settings: its name, icon and details, Start's message, and Verify Game Files. By `reluva-tool`: finding the game, and naming a file that's missing, cut short, or has one byte changed. Not checked: the Add Game window |
| 2026-12-25 | English | Linux, on a virtual screen | The data viewer in its window: Tab, the arrows on the Cards page, and Escape. Every page by `reluva-tool`, looked at. Not checked: the mouse in its window |
| 2026-12-25 | English | Linux, on a virtual screen | The game in its window, by mouse and keyboard: the opening cut short, a name typed, a menu, *Quit*, and the pause as the window lost the focus. Not checked: a controller, and a real screen |
| 2026-12-25 | English | Linux, without a window | 16 games for three people, beside the original in DOSBox ([playing.md](systems/playing.md#sources-and-checks)); and 24 games of random clicks and keys with the compiler's memory checks, nothing found. Also in its window, on a virtual screen: a turn with the walk into a room, a suggestion and the notes, and *Quit*. Not checked: a whole game by hand, and *Random Numbers* chosen in the launcher |
| 2026-12-25 | English | Linux, without a window | 7 games with computer players, beside the original in DOSBox, and 800 whole ones beside its code ([computers.md](systems/computers.md#sources-and-checks)); 13,800 more by `reluva-tool cluemd games`; and 24 games of random clicks and keys with the compiler's memory checks, nothing found. Also in its window, on a virtual screen: some turns with two computer players, and *Quit*. Not checked: a whole game by hand, and *Computer Players' Levels* chosen in the launcher |
| 2026-12-25 | English | Linux, without a window | Saved games beside the original in DOSBox ([saves.md](formats/saves.md#sources-and-checks)); the notes and the history beside its code ([printing.md](systems/printing.md#sources-and-checks)); 35 screens beside the CGA program ([interface.md](systems/interface.md#sources-and-checks)); and 27 games of random clicks and keys with the compiler's memory checks, half of them on CGA, saving, loading and printing too: nothing found. Also in its window, on a virtual screen, once 4:3 on EGA and once with square pixels on CGA: a turn, a game saved, loaded, and *Quit*. Not checked: the bell heard, a whole game by hand, and *Graphics* and *Picture Shape* chosen in the launcher |
| 2026-12-25 | English | Linux, in the launcher on a virtual screen, by an AI tool | All of the list above but the controller. Adding the game was with a stand-in for the system's folder picker. A walk of 7 steps and into the room took 6.4 seconds at 30, 60 and as many pictures a second as it could. Three whole games: one between three people, with a snoop, a secret passage, a wrong accusation and a right one; one where all three accused wrongly; and one that a computer player won after 36 suggestions. Also, without a window, 12 games of random clicks, keys, menu commands by key and changes of focus, at three frame rates, with the compiler's memory checks: nothing found. Not checked: a real screen, a real controller, the bell heard, 100 pictures a second, and a whole game played by a person |

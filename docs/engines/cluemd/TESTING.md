# Clue: Master Detective: testing

## Automated checks

### Unit tests

`tests/engines/cluemd/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `cluemd.unit.canvas` | Letters, frames and boxes in the screen's cells, and off its edges |
| `cluemd.unit.detection` | Recognising a made-up install, its names in either case; that no other engine takes its folder, nor it the 1998 Clue's; and Verify Game Files naming what's missing, damaged or cut short |
| `cluemd.unit.pictures` | The screens, the cards, the figures with each suspect's colours, and the font, for EGA and CGA; files too short, and lines too long |
| `cluemd.unit.program_data` | The text, the menus, the board and the pointers found in a made-up program; and programs with a wrong byte, refused or read but never crashing |
| `cluemd.unit.screens` | The alerts, their layout and every way to answer them; the menus and what each command does; the pointer; players chosen and names typed, with keys bound to the pointer too |

### The basic engine test

`cluemd.engine` (`tests/engines/cluemd/engine.cpp`), without the game's
files: a made-up install is found and played by mouse and keyboard, from the
title to *Quit*, against its record (`data/engine-record.txt`). Every page of
the data viewer is shown too, with keys and clicks.

### The game-files test

```sh
RELUVA_CLUEMD=/path/to/clue ctest --test-dir build -R '^cluemd\.gamedata' --output-on-failure
```

| Step | What it does |
|---|---|
| `release` | Recognises the release, and checks every file Reluva needs |
| `data` | Reads every picture for EGA and CGA, the font, the pointers, the text and the board, and compares their checksums |
| `play` | Plays from the title to *Quit*, and compares a picture of each scene, menu and alert |
| `viewer` | Draws each of the data viewer's pages |

### What the automated checks don't cover

- The windows: how the game's entry, icon and details look in the launcher,
  and how the game and the viewer's pages do on a screen.
- A real controller.

### Against the original

`reluva-tool cluemd play` takes moves, clicks and keys, and keeps pictures of
the screen. The same are sent to the game in DOSBox
([how it was set](REVERSE_ENGINEERING.md#methods)), and the pictures compared
pixel by pixel. For instance:

```sh
reluva-tool cluemd play /path/to/clue shots wait:16500 click:90,3 move:90,28 shot:file-menu
```

## A playthrough by hand

- [ ] Add the game's folder: its name, icon and details show, and no other
      game is offered for it.
- [ ] Verify Game Files says that nothing is wrong.
- [ ] Rename `CARDS.EGA`: Verify Game Files names it.
- [ ] Open the folder in `reluva-viewer`: Tab goes through six pages, and
      each does what its bottom line says. A click on the Board page chooses
      the place there.
- [ ] Play it: the title, the study, the dark, the study again, each cut
      short by a click.
- [ ] Open each menu and choose from it. Options → Pointer changes the
      glass for an arrow.
- [ ] Choose three players, and type a name with a space and a capital in it.
- [ ] *[ Start ]* says that the game can't be played yet. File → Quit goes
      back to the launcher.
- [ ] Switch to another window during the title: it's paused until you're
      back.
- [ ] With a controller: move the pointer, open a menu, choose a name to type
      and leave it, all without the mouse and the keyboard.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English | Linux, on a virtual screen | The game's entry, already in the launcher's settings: its name, icon and details, Start's message, and Verify Game Files. By `reluva-tool`: finding the game, and naming a file that's missing, cut short, or has one byte changed. Not checked: the Add Game window |
| 2026-12-25 | English | Linux, on a virtual screen | The data viewer in its window: Tab, the arrows on the Cards page, and Escape. Every page by `reluva-tool`, looked at. Not checked: the mouse in its window |
| 2026-12-25 | English | Linux, on a virtual screen | The game in its window, by mouse and keyboard: the opening cut short, a name typed, a menu, *Quit*, and the pause as the window lost the focus. Not checked: a controller, and a real screen |

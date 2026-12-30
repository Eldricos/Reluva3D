# SimAnt: testing

## Automated checks

### Unit tests

`tests/engines/simant/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `simant.unit.detection` | Recognising a made-up install, importing it, and Verify Game Files naming what's missing or damaged |
| `simant.unit.controls` | The keys and buttons the program is given: by default, changed, repeating, and in a dialog |
| `simant.unit.help` | Topics' titles without their numbers, and a help file that's missing |
| `simant.unit.game_folders` | Writing beside the game's folder, never in it, and listing both |

### The basic engine test

`simant.engine` (`tests/engines/simant/engine.cpp`), without the game's
files: a small program of our own is run in SimAnt's place at each screen
size, against its record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_SIMANT=/path/to/simant ctest --test-dir build -j4 -R '^simant\.gamedata' --output-on-failure
```

`reluva-tool simant play` plays the game from the scripts in
`tests/engines/simant/scripts/`, on a clock of its own, so each run is the
same. The records hold checksums of what was on the screen, and whether
there was sound; the pictures are left in `build/gamedata/simant/`.

| Step | What it plays |
|---|---|
| `release` | Recognising the release |
| `quick` | A quick game: windows, sound, the arrow keys' pointer |
| `full` | A full game, by the yard and the surface, at Ultra |
| `tutorial`, `experimental` | Those games' beginnings |
| `save` | A game saved, in Reluva's folder and not the game's |
| `quit` | That game loaded, and the game's own Quit |
| `controls` | Two controls changed, and the same keys typed in a dialog |
| `help` | The help by F1, the `?` button, the menu and the help pointer: links, a picture clicked, the index, and leaving from it; then by a controller, with changed controls |
| `screen-size` | The larger desktops, and the help on one |
| `content` | Mod profiles over the game's copy: the files its program finds with none, an empty profile, a test mod (a copy of `SHARED.DAT`, a patch to `SIMANTW.EXE` and a script) and safe mode; a rival's file taken from the release; the program run to its title; the folders unchanged ([systems/content.md](systems/content.md)) |
| `translation` | A pack in French made from the game's words, held up to the game, and the English as its own translation held up to it: one letter of the help its font hasn't ([systems/translation.md](systems/translation.md)) |
| `translation-play` | The tutorial and save scripts with a made-up pack, which changes every shot, and with the English as its own translation, whose shots are the game's; `zéq` typed into Save As with the made-up pack, saved as `Z_Q.ANT` |

### What the automated checks don't cover

How it sounds; how fast it is; a game won; a controller in hand.

## A playthrough by hand

- [ ] Add the game's folder: its name, icon, version and details show.
- [ ] Start it; click past the title; go through the tutorial.
- [ ] A quick game: move the ant, recruit, fight, dig, to a win.
- [ ] Each window from the Window menu and the buttons.
- [ ] Music and Sound Effects off and on from Options.
- [ ] F1; click a link, a picture, and Topics; search in Find; Esc.
- [ ] Shift+F1, then click a button or window: its own page opens.
- [ ] Save, quit with the game's own Quit, start again and load it.
- [ ] Change a control in Game Controls, and use it.
- [ ] A full game, mating and placing queens in the yard and the house.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-30 | 1.34 | Linux | The `translation` and `translation-play` steps; with a made-up pack, looking at the pictures: the tutorial's bubbles, the menus, the Save As dialog, the saved message and the ribbon's Game Paused; `zéq` typed into Save As, drawn there |
| 2026-12-29 | 1.34 | Linux | The `content` step, and the `quick` step with mods' start in place |
| 2026-12-23 | 1.34 | Linux | By scripts, looking at the pictures: every step above; two games of 150 seconds with random clicks and keys. In Reluva's window, the launcher's entry and the title |
| 2026-12-23 | 1.34 | Linux, on a virtual screen | In Reluva's window, by sent keys and clicks. Losing the focus, in play and in the help: the picture, time and sound stop and go on, and a held arrow is let go. Full screen and back, resizing, and the pointer's place in both. Screenshots in a window and full screen. Alt+Enter and Alt+Tab leave the menus shut; 25 times a menu opened and closed. Leaving by Ctrl+F5; the launch count, last played and play time without the pauses. Not checked: a real controller, or by a person |
| 2026-12-23 | 1.34 | Linux, on a virtual screen | Pause/Break, by sent keys. In play with an arrow held, under a menu, while dragging a window, in Save As and in the help: the picture and sound stop and go on, what was held is let go, and keys pressed meanwhile are ignored. Losing the focus while paused leaves it paused. Closing the window or Ctrl+F5 while paused asks, and playing on isn't paused. Play time leaves the pauses out |

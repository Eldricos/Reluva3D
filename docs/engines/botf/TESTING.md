# Star Trek: Birth of the Federation: testing

## Automated checks

### Unit tests

`tests/engines/botf/unit/`, a file per topic, each a suite
`botf.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `botf.unit.detection` | Recognising the game, and an unknown release by its files' names; importing a minimum install and its CD's music, movies and narration, the CD alone incomplete, and the import missing nothing |
| `botf.unit.archives` | `Stbof.ini` edited as the game does (a played copy unchanged byte for byte, the installer's with keys added in the game's order); `alt.res`'s LZSS (with bytes from the retail file's start, a round trip, and the window's fill) and directory, a saved game's name, description and turn, the `.snd` archives' layouts, finding files through `Stbof.ini` |
| `botf.unit.fonts` | The `.fnt` fonts' glyphs found by their frames, drawing and wrapping text |
| `botf.unit.tables` | The `.tdb` text tables, the data tables' layouts (and that every built-in layout fits its records), `lexicon.dic` |
| `botf.unit.layouts` | The `.wdf` layouts (nested windows, each widget type, cut-short files), the `.mnu` menus, the colour key, dimmed pictures |
| `botf.unit.screens` | The main menu's buttons, with and without a game in progress; the options and setup read from `Stbof.ini`; the options screen's settings' lists and volumes (clicked and dragged); the Hall of Fame's rows and Return; the menu music's order; Multiplayer Setup's panels, fields, the address book, Tab and the password's limit; Load Game's slots (an empty one, choosing, Accept), and Save Game's (an empty one chosen, its description typed and erased, up to its field's width, the cursor's place and flashing); the game setup screen's controls and their choices; the empire selection screen's choosing and buttons |

IMA ADPCM without a WAV header, which the `.snd` archives need, is
checked with the shared audio code, in `common.unit.audio`.

### The basic engine test

`botf.engine` (`tests/engines/botf/engine.cpp`), without the game's
files: an install of its own (a `stbof.res` with a main menu, the
options, Load Game, Hall of Fame, game setup and empire selection
layouts, two saved games, pictures of plain colours, fonts and a
`lexicon.dic`), recognised as an unknown release, then the game run
headless: the main menu, a button pointed at and a dimmed one pressed,
New Single Player Game, the setup screen clicked (a setting, an empire's
level, Shift and every empire's), Accept, an empire chosen, Cancel back to
the setup and the menu, a new game again accepted back to the menu; the
options, a setting changed and a volume dragged, then cancelled; the
options again, tactical combat changed and accepted, and a new game's
setup showing it; Load Game, an empty slot clicked, a save chosen and
accepted; the Hall of Fame and its Return; Multiplayer Setup, Host,
Network and a game's name typed, then Cancel; and Quit Game. Each screen's checksum is in its record,
with the `Stbof.ini` and the save the run wrote to Reluva's folder for the
game, the install's own left as they were
(`data/engine-record.txt`).

### The game-files test

Point `RELUVA_BOTF` at the game's folder (the install, the one holding
`trek.exe` and `stbof.res`) and run the steps labelled `gamedata`
(`tests/engines/botf/gamedata.cmake`):

    RELUVA_BOTF=/path/to/BotF ctest --test-dir build -L gamedata -R botf

On Windows: `set RELUVA_BOTF=C:\Games\BotF`, then
`ctest --test-dir build -C Release -L gamedata -R botf`. Without the
variable the steps show as skipped.

| Step | What it runs |
|---|---|
| `botf.gamedata.release` | What the game is (`detect`) |
| `botf.gamedata.files` | Every file of `stbof.res` read with its reader (pictures, animations, fonts, text and data tables, layouts, menus, the lexicon), every file of `alt.res`, and every sound of the `.snd` archives decoded (`botf check`) |
| `botf.gamedata.saves` | Every saved game in the folder read into a game state and written back, the same byte for byte (`botf saves`) |
| `botf.gamedata.play` | The game itself, headless, as below (`botf game-run`) |
| `botf.gamedata.viewer` | The data viewer, headless, as below (`botf viewer-run`) |

`reluva-tool botf game-run <game folder> [-shots <folder>]` plays the game
on a System with no window whose clock moves only as the game waits, so
every run is the same, clicking the game's own buttons where its layouts
put them: the opening movie skipped, Load Game and the first slot's game
opened on the galaxy screen, a right click for the game menu and the
system screen, Esc to the main menu, Save Game into the sixth slot, the
options accepted, and Quit Game. It prints a checksum of every screen
shown, the saved game's description, and whether `Stbof.ini` was written;
the saves go to a folder of its own, not the install. `-shots` writes a
screen a second as PNG files, to look at.

`reluva-tool botf viewer-run <game folder> [-shots <folder>]` runs the
data viewer the same way: **Tab** through the pictures, fonts, sounds,
text, data tables and layouts, two or three keys on each, round to the
pictures, and **Esc**. It prints a checksum of every screen shown, the
window's titles, and whether Esc ended it.

The records are in `tests/engines/botf/data/gamedata/`: `english`, the
English retail install with its four tutorial saves; `german`, the
German CD's `GERMAN` folder, which has the same files as a German
install but for `sfx.snd`. Make others with `RELUVA_GAMEDATA_UPDATE=1`.

### What the automated checks don't cover

How the screens look against the original: their pictures, their text's
colours, what pressed buttons and the main menu behind look like.

## A playthrough by hand

1. Add the game's folder in the launcher; it's recognised as Star Trek:
   Birth of the Federation.
2. Run it: the opening movie with its sound (a key or a click skips it),
   then the main menu, Continue, Save Game and Retire dimmed; the
   button under the pointer lit.
3. New Single Player Game: the game setup screen over the dimmed menu,
   with every value as the manual's defaults (Early, Many, Normal, None,
   On, Manual, Domination, Irregular, Medium).
4. Click each control round its choices; Shift and a click on an empire's
   level sets every empire's.
5. Accept: the empire selection screen, each empire's level as set.
   Point at each empire for its description; click one to choose it.
6. Cancel goes back to the setup, with its settings kept, and its Cancel
   to the main menu.
7. Options: the options screen, every volume full, Manual, On, Yes. Click
   and drag along a volume bar; click each setting. Cancel, then Options
   again: nothing changed. Change Tactical Combat, Accept, then New Single
   Player Game: the setup shows Automatic.
8. Load Game: the install's saved games in their slots, the tutorials
   among them. Click one: it lights. Accept comes back to the main menu.
9. Hall of Fame: its own screen, the list empty. Return comes back to the
   main menu.
10. New Multiplayer Game: Host, then Network, Modem and Serial, each
    showing its panel; type in the three fields, Tab between them. Cancel
    comes back. Quit Game leaves.
11. In `reluva-viewer`, every page: every picture, font, sound, table and
    layout opens.

### The launcher

With the game's own files, in the launcher, not checked yet. Without a
window, in December 2026: `trek.exe` holds an icon (one `RT_GROUP_ICON`
resource), and `reluva-tool import` of a folder holding the install and
the CD copied the install, then the CD's `music.snd` and its `ENGLISH`
folder's movie, the copy recognised as the English release.

1. The library: the game's icon (from `trek.exe`), the details panel, and
   the version 1.0.2 in its column and, where chosen, in the window title.
2. Rename the install's folder: the game shows as missing; Locate Game
   finds it again. A minimum install without the CD's files: Missing
   Content names the music and movies, and goes once they're copied in.
3. Import Game... with the install, then the CD: the music, movies and
   narration copied.
4. Documents: the tutorial and the readme open.
5. Switch away from the game and back: the menu music stops and goes on,
   and the frame shown is as it should be.
6. Game Controls: each of the game's controls with the keyboard, the mouse
   and a controller, and the controller monitor's Live Action Preview;
   Game Menu on the galaxy and system screens.
7. Manual pause on the menus and the galaxy screen; the frame rate capped
   at 60.
8. The master volume turned down: the music and sounds quieter.
9. Options changed and a game saved: in Reluva's folder for the game, not
   the install, and Backup and Restore taking them.
10. Play statistics after a session.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English retail install, German CD | Linux (headless) | The game-files test's steps, every one passing, and screenshots of its play runs: the main menu, Load Game, a tutorial's galaxy and system screens, Save Game, in both languages |
| November 2026 | English retail | Windows (by the user) and Linux (headless) | The screens' text over stills of a recording; the viewer's pages on the game's files (in the ReluvaBOTF repository, before the move) |

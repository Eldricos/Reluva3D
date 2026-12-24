# The Mystery of the Mummy: testing

## Automated checks

### Unit tests

`tests/engines/phoenixvr/unit/`, a file per topic, each a suite
`phoenixvr.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `phoenixvr.unit.colour` | The game's 16-bit colour: 5-6-5 kept in RGBA, a TGA's nearest levels and its dither, the blend on 5-6-5's channels |
| `phoenixvr.unit.controls` | The controls in Game Controls: every action and its default inputs; the mouse, its buttons and the keys by default, a press between steps kept; a controller's stick by time, its buttons, let go when it's gone; the controls remapped to other keys, the old key the game's again, and the mouse's movement bound to an action |
| `phoenixvr.unit.detection` | Recognising the game's releases, and a Phoenix VR folder not in the table |
| `phoenixvr.unit.game` | A level played without pictures: its first warp's deferred goto, one to where it is loading it again, a click's goto, `Go_Back`, the commands not known reported once; sprites loaded and shown, `Event`, a sprite's `[stest]` clicked, `Sprite_ScreenV`; `Display_Message` with its voice and time, the sounds played over and over not started again, the music; the items' commands and their values, `Lock`, `Display` going to the inventory and back; the movies found in the level's and the game's folders, the script waiting for them, one not there; the menus by their buttons, the messages noted, a panel's warp, `Call`'s depth, `Main_Menu`, a new game, the game's own script; a game saved from the general menu and its file, loaded in the same level, from another and from the main menu, the letters and three items a level's end keeps; a puzzle done, the gauge's event 1000 and the timers' events in a script, the gauge saved and loaded, both reset at a level's end; a torch made by clicks in the inventory, the second stick refused, the warning and the gauge's warp, the oil lamp, the parcel opened and the bag's letter read; `Set_Jump_Key`'s keys set, cleared, all cleared, `_BACK` and the wrong count reported; `Listen_Anim`'s events one a frame, one stopped never run, and `Console_Message`; the plain panel 10 shown, nothing reported; `Play_Sound` started each time |
| `phoenixvr.unit.griddlers` | Level 5's picture grid: a cell filled, marked, emptied and undone, not toggled; the drag along a row, a column and on a slant; the cells before and past the grid; solved, and the cheat; the picture drawn, a cell's tenth column from the piece's next row; the pattern read from a `game.exe` made by hand, and refused when it isn't one; the grid played through a script, the right button undoing |
| `phoenixvr.unit.letterboard` | Level 4's letters' board: the boxes and the sentence read from a `game.exe` made by hand; in a script, a letter put in its box, taken out, the sentence made to `LETTER_VICTORY`, the board emptied, and no `game.exe` reported |
| `phoenixvr.unit.interpreter` | Running scripts: values and constants, assignments, conditions with each comparison, the counting commands, the ends, which of a test's parts runs when, `Event`'s kinds, the sprites' clicks |
| `phoenixvr.unit.inventory` | The inventory: each command's value, the uses, the cells taken and freed, the scroll, the cells' boxes, a click taking, putting back and moving an item, a lock; the special items' callbacks by their names, an old name kept used up, a use of one not in the hand, the callbacks and the parcel saved and read back; a level's end letting the hidden items go, so a used-up one can be had again |
| `phoenixvr.unit.notebook` | The notebook: messages noted once, the lines' dates, a page's lines newest first, the pages kept going back and forth |
| `phoenixvr.unit.look` | Looking round: the mode a still and a panorama take, each mode's pointer and turning, the clip, the keys and the zoom, the pointer put on a direction |
| `phoenixvr.unit.messages` | The messages: the font's wrapping by words, the lines left out, the ink and the colours, the time shown and its text, where it's drawn and its size |
| `phoenixvr.unit.movie` | A movie played: its frames decoded by the clock, its end, drawn in the middle of the screen and cut to it |
| `phoenixvr.unit.panorama` | Drawing a panorama: each face where the angles say, and the direction under a point and back |
| `phoenixvr.unit.pointers` | The game's pointers: which is shown and its fallbacks, `Load_Cursors`' five and their hot points, where and how one is drawn |
| `phoenixvr.unit.sounds` | The sounds: the 127 channels taken and given way, stopped by name in any case, a count of 3 played three times and 1 once, the music in place of the other, played without a mixer |
| `phoenixvr.unit.sprites` | The sprites: loading, frames and hot points, the slots and emptying them, the frames' run and loop, drawing, what the pointer is over |
| `phoenixvr.unit.progress` | The [achievements'](systems/achievements.md) facts, each in its own level only; achievements earned, and not by what a save holds; the end; a jump key that does nothing in a fair session and works in a casual one; the files fair play checks, a script, a hot spot's file and `game.exe` changed, one added |
| `phoenixvr.unit.puzzles` | The puzzles in order and in any order, a step out of order or with the wrong value, the status counting on, `Puzzle_Solution`; the gauge's first move, its frames, paused by a menu, full once; the timers up and down, their events in order, stopped, started by an event |
| `phoenixvr.unit.save` | Saved games: a file laid out by hand read, every part, and written again the same; a bad header, version or a file cut short refused |
| `phoenixvr.unit.script` | Reading scripts (each mark, a test's unmarked lines apart, each comparison, both comments, the errors) and hot spots, their bounds in either order the shorter way round |
| `phoenixvr.unit.text` | The text lists' lines, and `display_message`'s numbers and counts |
| `phoenixvr.unit.vr` | The pictures' chunks, and 4X's DCT codec on blocks coded by hand: the pictures' and the frames' formulas, the frames' dither |
| `phoenixvr.unit.import` | Importing from the CD's files or an install, the CD's leftovers left behind; an install that isn't Full not played as it is, and imported with the CD's files it lacks, its own kept |

The movies' decoder is shared code, with its own suite,
`common.unit.fourxm` (`tests/common/fourxm.cpp`): an intra frame, the
transform on values from `game.exe`'s own, a predicted frame's every way
down to a pair of pixels, the ADPCM sound, and a movie with a frame in
pieces.

### Checked against game.exe's own code

`tools/phoenixvr-re/compare.sh` runs `game.exe`'s movie decoders under
the Unicorn emulator on every movie of a copy of the game and compares
their pictures and sound with Reluva's, frame by frame and sample by
sample ([tools/phoenixvr-re/](../../../../../tools/phoenixvr-re/README.md)).
It is a research tool, not part of the tests, as it needs the game.

`reluva-tool phoenixvr original` runs the whole of `game.exe` in
Reluva's x86 emulator with no window, driven by a file of moves, and
writes its screens and its saves, to be set beside Reluva's
([research/running.md](research/running.md)). It is a research tool too.

### The basic engine test

`phoenixvr.engine` (`tests/engines/phoenixvr/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`); and *Verify Game
Files* on a made-up install, whole, then without one level's script and
with another's not a script.

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest
(`everyGame()`): its details record and its known-issues page, its
controls (the launcher's alone), Continue Game, pause and the frame cap,
its ReadMe, its icon's files and its plain name. Continue Game's load,
over the main menu as soon as it's shown, is in `phoenixvr.unit.game`.

### The game-files test

Point `RELUVA_SHMUMMY` at the game's folder (an install, or the CD's game
folder or a copy of it: the one holding `game.exe` and `Script.lst`), or
add the game in the launcher, and run the steps labelled `gamedata`
(`tests/engines/phoenixvr/gamedata.cmake`):

    RELUVA_SHMUMMY=/path/to/Mummy ctest --test-dir build -L gamedata -R phoenixvr

On Windows: `set RELUVA_SHMUMMY=C:\Games\Mummy`, then
`ctest --test-dir build -C Release -L gamedata -R phoenixvr`. Without the
variable or a launcher entry the steps show as skipped.

| Step | What it runs |
|---|---|
| `phoenixvr.gamedata.release` | What the game is (`detect`) |
| `phoenixvr.gamedata.play-files` | The files fair play checks are the release's (`play-files`) |
| `phoenixvr.gamedata.files` | Every Targa picture, WAV sound and text list read, each with a checksum of what it reads as (`files-check -v`) |
| `phoenixvr.gamedata.scripts` | Every script read, each warp's files looked for, the commands counted (`script-check`) |
| `phoenixvr.gamedata.pictures` | Every VR picture decoded, with each frame of its animations put on it, a checksum of each (`vr-check -v`) |
| `phoenixvr.gamedata.movies` | Every movie's frames and sound decoded, a checksum of each (`4xm-check -v`); the longest step, about three minutes |
| `phoenixvr.gamedata.play` | The whole game played without a window, from a new game to `Exit_Game`, by `playthroughs/level1.txt` to `level5.txt` ([below](#a-playthrough-by-hand)): what each move changed |
| `phoenixvr.gamedata.progress` | The [achievements](systems/achievements.md) the same moves earn, with `playthroughs/extras.txt`'s put in among them for what they pass by (`play -progress -extras`): all of them |

The `-v` listings name each file by its path from the game's folder in
lower case, in that order, so a copy whose letters' case differs, or
whose disk lists its files in another order, gives the same record.
Each step's output is checksummed into a record in
`tests/engines/phoenixvr/data/gamedata/english/`, made on Linux from the
English Windows CD's game folder; the output itself is kept in
`build/gamedata/phoenixvr/<step>/`, the last run's beside it. A change
that's meant: run with `RELUVA_GAMEDATA_UPDATE=1`, and look at what
changed in the outputs before keeping the records.

### What the automated checks don't cover

What a player sees and hears in a level beyond the pictures checked by
hand below; the movies and sounds as they play in a level; the game
played in the window (done by hand, below).

## A playthrough by hand

`reluva-tool phoenixvr play <game folder> <level> [moves]` plays a level
without a window, the main menu with its buttons for an empty level
(`""`), from a list of moves, one a line: `click <n>` on the
warp's hot spot *n*, `hold <item>` to take an item in the hand through
the inventory (its rows moved by the arrows to the item, what the hand
held put back first), `put <item> <onto>`
to put one to another there, `screen <x> <y> [click]`, `point <yaw> <pitch> [click]`,
`drag <x0> <y0> <x1> <y1>` to press, move and let go on the screen,
`sprite <slot> [click]` on a warp sprite, `key <key>` (a letter or a
Windows key code), `wait <seconds>`, `spots`, `items`,
`var <name> [value]`, `goto <warp>`, `shot <file.png>`, `save <n>` and
`load <n>`. `save` saves as a player does, through the frame's notebook
button and the general menu, so the save keeps the warp to go back to.
To work out where to point in the window: `face <n>` turns the view to
the middle of spot *n*, `where <n>` says whether the screen's middle is
in it (or where the view is), `pointer` gives the pointer's place on the
screen, and after `trace` each click of the level's moves says where it
was and the view's angles; after `sounds` it lists each sound and music
started, as `sound <file>` or `music <file>`. After
each move it says what changed: the warp, the panel, the message, the
hand, the items, and what the scripts reported. The movies are passed
over. When the level ends, it says what is kept for the next; given more
lists of moves, it goes on with the next level, one list each. When the
game ends (`Exit_Game`), it says so. `-progress` before the game's
folder also prints what achievements are judged by as it changes, and the
ones earned; `-extras <file>` puts a file's moves in among the lists',
each run of them under a line `before <level>: <the move they go before>`.

In the window, the developer setting **Developer: Console Output**
(`debug_level`, built in with developer keys) set to 1 has the scripts'
reports on the console as the game runs, and each movie's start and
end. With it, the developer key **Shift+F12** puts where the player is
on the console: the warp, the panel, the pointer's mode, the view's yaw
and pitch, the pointer's place on the screen and its yaw and pitch, and
the hot spot under it.

To play the game in the window from the moves, run them with `trace`
first: each click then says where it was (the screen point, the
pointer's yaw and pitch, the pointer's mode, the hot spot and the warp),
and each drag its two points. A program sending the mouse and keys can
then play the same clicks in the window, asking with Shift+F12 where
the player is: in a panorama it turns the view by pushing at the edges
until the click's direction is on the screen (the screen point found as
the game finds it), off the frame's two buttons, and moves the pointer
there until the same hot spot is under it; elsewhere it moves to the screen point. It waits for the
click's warp before each, and skips the movies with the space bar.
[`tests/engines/phoenixvr/playthroughs/window.py`](../../../../../tests/engines/phoenixvr/playthroughs/window.py)
does that, through XTest (Xvfb will do), with the game started at its
logos or main menu: it measures the mouse's unit in the main menu,
starts a new game and plays every move to the end, about an hour and a
half; it can go on from a given move, and a file named `stop` stops it
between moves. Its first lines say how to run it. Under Xvfb, keep a
client connected to the display, as the display can go when the game's
window, its last client, closes.

[`tests/engines/phoenixvr/playthroughs/level1.txt`](../../../../../tests/engines/phoenixvr/playthroughs/level1.txt)
plays level 1 from the hall to the study's fire: the safe's dates, the
key and the five seals, the tool box, the sarcophagus' lock, the oiled
doors, the store room's box and cupboard, Elisabeth's photo, the door of
four seals, and the stove. It ends the level with only the bandage kept,
and nothing reported but the missing `TEXT_JP` letter
([menus.md](systems/menus.md#the-letters-panel-8)).

[`tests/engines/phoenixvr/playthroughs/level2.txt`](../../../../../tests/engines/phoenixvr/playthroughs/level2.txt)
plays level 2 after level 1's list
(`play <game folder> level1 level1.txt level2.txt`): the library's seven
books and the key, the fork, the pipe cleaner, the note, the fake
register and the soap, the lavender door, the painting and the cane, the
lion's package opened, the bedroom's mosaics, drawer and fan, the study's
safe with the scarab, the slider solved in 50 moves (its `A` key, which
skips it, tried too), the cupboard's sceptre and the statue. It ends the
level with the bandage and the ribbon kept, and nothing reported but the
`TEXT_JP` letter.

[`tests/engines/phoenixvr/playthroughs/level3.txt`](../../../../../tests/engines/phoenixvr/playthroughs/level3.txt)
plays level 3 after the two before
(`play <game folder> level1 level1.txt level2.txt level3.txt`): the wine
cellar's divan, its bar's bottles and tiles (17 moves), a torch made in
the inventory, the laboratory's jar, chair and shelf's keys, the store
room's four elements, oil lamp and panel, the mirrors and the coin, the
tomb's water and its four statuettes. It ends the level with the bandage
and the ribbon still kept. Besides the `TEXT_JP` letter, one thing is
reported: `metal-lever3.wav`, the sound of the tiles solved, which the
game's files don't have.

[`tests/engines/phoenixvr/playthroughs/level4.txt`](../../../../../tests/engines/phoenixvr/playthroughs/level4.txt)
plays level 4 after the three before
(`play <game folder> level1 level1.txt level2.txt level3.txt level4.txt`):
the cellar's fire put out with the buckets, the desk wedged with the
wood, the chain and the powder, the wells' lantern, brush and bottle,
the stone door, the hall's hairpin, burnt letter, note, lit lantern and
levers, the corridor's three hooks and the cloth, the salon against its
gauge with the spear, the curtains and the shield, the letters' board
spelt, the hole cut with the bottle, and the clock's gear, hooks, cups
and key. It ends the level with the bandage, the ribbon and the cloth
kept. Reported besides the `TEXT_JP` letter: the two animations the
pictures haven't (`wood`, `desk`), and the `[VAR]` lines of
`Console_Message`.

[`tests/engines/phoenixvr/playthroughs/level5.txt`](../../../../../tests/engines/phoenixvr/playthroughs/level5.txt)
plays level 5 after the four before, to the game's end
(`play <game folder> level1 level1.txt ... level5.txt`): the library's
power, its boiler's fire put out and its steam let out, the ladder, the
funnel and two letters, the candle, the carpets, the vase and its
balance, the dagger forcing four chests, the squares, the two lamps put
together, the axe, the cup and the bowls, the griddlers solved in 76
drags, the lever and the passage, the lamp lit at the book, the rope put
to the axe, the wooden box, and the machine fed and its bomb lit; then
the end's movies and `Exit_Game`. Reported besides the `TEXT_JP`
letter: five animations the pictures haven't (`stair1`, `axe` twice,
`lamp`, `book`).

Against recordings of the original (a longplay of the five levels,
640 x 480): screens of Reluva's (`play`'s `shot`) set beside the
recording's frames most like them, found by correlation, and its
panoramas matched to `vr-view`'s over the yaw, pitch and zoom (by
scripts kept outside the repository, as the recordings are). Still to
do: the notebook and the gauge's end, which the recordings don't show.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 24 December 2026 | English, Windows CD | Linux, a virtual display | [Achievements](systems/achievements.md): the whole game played without a window with `extras.txt`'s moves earned all 30, and without them 24; in `reluva`, a fair session from saves earned two by the mouse, and nothing by loading; a copy with a byte added to a `.tst` was refused. All eight game-files steps passed |
| December 2026 | English, Windows CD | Linux | The launcher's hooks on the installed game: *Verify Game Files* passes, the Full install needs no CD, and a save made by `play`'s `save 2` is listed as "Slot 3, Level 1" with its file's time. The icon read from `game.exe`, `shicon.ico` and the setup's |
| December 2026 | English, Windows CD | Linux | Game Controls under Xvfb: the ten actions listed with their defaults, and the note that the game has no key settings of its own. With Skip Movie (Esc) bound to K and Start, and Click to Enter: Esc no longer skips the logos and K does; on the main menu the left button no longer presses New Game and Enter does, the intro starting. The window's own Add Binding didn't open its capture under Xvfb with no window manager, so the bindings were written as its Save writes them. No controller there: the pads are checked by `phoenixvr.unit.controls` |
| December 2026 | English, Windows CD | Linux | The launcher under Xvfb, with its folder dialog answered by a stand-in for `zenity`: *Add Game* on a Medium install (`install=1`, no `credits.4xm`) opens Discs Needed with the engine's reason; *Add Disc...* on a copy of the CD adds the one file it lacks, and the import plays from its logos. The library shows the game's icon, its details, the Readme and play statistics. *Saved Games* lists the play tool's saves newest first, and Continue Game loads them, level 1's hall and level 4's salon, with no logos. Manual pause (the Manual Pause setting) dims the frame and says so in the title, and Pause/Break resumes; losing focus pauses too. With the salon's gauge running, the pause's frame is black, and the gauge didn't move over 40 seconds paused, then ran out in the next 40 played, Holmes found dead as the game has it. F12 saves the game's picture without the bars. The title's language and frame rate shown; the frame cap held at 60 and 90 with VSync off, and at 60 with the frames once a step; 120 not reached by Xvfb's drawing (about 110 uncapped), and a cap of 30, under the game's 60, dropped by the launcher; VSync on at 60. *Locate Game* after the folder was moved: a Medium install refused with Discs Needed, the moved folder taken, the play history kept. *Verify Game Files* passes, and names `level3/Script.lst` as missing when it's taken away. Not checked: the sound (Xvfb has no audio device) |
| December 2026 | English, Windows CD | Linux | `game.exe` run in Reluva's x86 emulator ([research/running.md](research/running.md)): the boxes to leave, over the panel, the general menu's the same as Reluva's at every pixel; level 1's first message; a save in level 1's hall the same to the byte but for the unset bytes, the game's folder and the time, its picture's blend and caption the same; each game's save loaded by the other, the hall and frame the same but for the pointer |
| December 2026 | English, Windows CD | Linux | The colours against `game.exe`'s own converters run under emulation: all 266 `.vr` pictures and their 1,559 frames (0x452020, 0x453b90, 0x457450) and all 429 `.tga` files (0x458630), every pixel the same 5-6-5 colour; the panorama drawer at random views, its filter on and off, the same at every pixel but the filter's last row; level 1's hall drawn in 16 bits through the filter, as the game starts ([colour.md](systems/colour.md#sources-and-checks)) |
| December 2026 | English, Windows CD | Linux | The whole game in the window under Xvfb, by `window.py` from a new game: all 1230 moves of the five levels, the end's movies and the credits, the window closed by `Exit_Game`; the same lines reported as by `play` |
| December 2026 | English, Windows CD | Linux | The letters closed over the frame's bag (`phoenixvr.unit.game`): let go there once the room is back, the inventory not opened, as in the recordings, where 25 of 26 closings leave it shut; a press after it opening it |
| December 2026 | English, Windows CD | Linux | A movie's sound track (`common.unit.fourxm`, `phoenixvr.unit.game`): a movie of two, the second heard by its place, its chunks by its number, none past the last; `SH_Play_Movie`'s track passed to the player |
| December 2026 | English, Windows CD | Linux | The gauge with no panel at all (`phoenixvr.unit.game`): going on under the frame, waiting once the frame is taken away |
| December 2026 | English, Windows CD | Linux | The items' messages (`phoenixvr.unit.messages`): one put up while a message's time goes on goes with it; with none going, it stays |
| December 2026 | English, Windows CD | Linux | Saves' volumes and paths (`phoenixvr.unit.game`): a save given a music volume of 0.5 and a sound volume of 0.25, loaded from the main menu; `MUSIC` 50, and the next save has the same volumes, its music `Level1\tune.wav` at 0.5 |
| December 2026 | English, Windows CD | Linux | The clicks as the game takes them: a hot spot on the press, the inventory's cells and the saved games' slots when let go, all five levels played through by the game-files test ([inventory.md](systems/inventory.md#the-inventorys-screen), [saves.md](systems/saves.md)) |
| December 2026 | English, Windows CD | Linux | The pointer in the window over level 1's hall, blended as the software drawer blends pictures (0x442c80): its edges as before, no fringe ([pointers.md](systems/pointers.md#where-its-drawn)) |
| December 2026 | English, Windows CD | Linux | The panorama against game.exe's software drawer run under emulation: level 1's `warpab.vr` and a strip of numbered texels, at the first view and at random yaws, pitches and zooms, the same texel at every pixel; with the filter, within a step of 5-6-5 but for the last row. Against the recordings, each level's first view now at the game's 85°, correlated 0.93 to 0.996 with the filter on ([panorama.md](systems/panorama.md#sources-and-checks)) |
| December 2026 | English, Windows CD | Linux | Esc in the window: in the main menu and in level 1's hall it leaves nothing, the game going on; a movie still skipped by it ([menus.md](systems/menus.md#how-the-game-runs)) |
| December 2026 | English, Windows CD | Linux | The options' filter slider in the window: its knob on the middle step at first, "Filtering" and the hand over the track, pressed near its left end to the first step, the knob there ([menus.md](systems/menus.md#the-options-panel-4)) |
| December 2026 | English, Windows CD | Linux | The menus' buttons in the window: the main menu's options drawn over with its tip, as the recordings show the general menu's way back; the box asking whether to leave, its question in three lines, Cancel taking it away and OK closing the window ([menus.md](systems/menus.md#the-buttons)) |
| December 2026 | English, Windows CD | Linux | Against a longplay recording of the original: level 1's hall, its frame, buttons, message box, font and wrapping on Reluva's to the pixel; the safe's close-up the same, the bag gone from it a frame after; the inventory's screen the same but for the message, which the original takes away when a panel is shown and Reluva now does; each level's first view facing and level where Reluva's does, but zoomed about 82.5° to Reluva's 85° ([panorama.md](systems/panorama.md#open-questions)) |
| December 2026 | English, Windows CD | Linux | Against the same recordings, which are of Wanadoo's release (its logos and credits other movies): a shot after each of the five levels' moves set beside the recording's frame most like it; the close-ups the same (level 1's photographs and seal door, level 2's slider and cabinet, level 3's stones, riddles, chessboard and bowl, level 4's letters' board and mirror, level 5's griddlers, its clues and bowls); the main and general menus and the options to the pixel but for the options' slider; Elisabeth's letter; level 1's messages each up for its script's time; `safe.4xm` at 24 frames a second and the logos at 25, their frames the same. Not in the recordings: the notebook, the gauge's end |
| December 2026 | English, Windows CD | Linux | The sounds against the same recordings: every level's voices and sounds found in the recording's sound by cross-correlation and set beside what Reluva starts on the playthrough's moves (`play`'s `sounds`); each heard as its file, at its pitch, at one level with the rest; every `Display_Message` with its voice; the music back after the movies and changed as the scripts say. A movie's sound 0.46 seconds after its first frame is the recording's own lag, its voices 0.26 to 0.46 seconds after their boxes; level 3's music jumping back once is a cut in the recording ([sound.md](systems/sound.md#sources-and-checks)) |
| December 2026 | English, Windows CD | Linux | The griddlers' cells against the longplay recordings: the solved grid's 447 filled and 452 marked cells averaged, the pencil's and chalk's pixels where the game steps through them, its tenth column from the piece's next row, and the pixels past the piece as dark as the picture's grid lines under them ([puzzles.md](systems/puzzles.md#in-reluva)) |
| December 2026 | English, Windows CD | Linux | Against the longplay recordings: five saves' thumbnails in the saving menu set against the frames they were taken from, put through the game's averages, the TGA's dither and the drawing at alpha 239; the recording's 5-6-5 widened by repeating its top bits (red 91.5 seen, 91.5 so and 89.0 with zeros), and drawn without the alpha every channel 3 to 11 levels too bright ([saves.md](systems/saves.md#the-screens-picture)) |
| December 2026 | English, Windows CD | Linux | A save's picture (`play`'s `shot` and `save` in level 1's hall, `phoenixvr.unit.game`): the hall's left 540 x 480 averaged in blocks of 4 x 4 into the slot's hole, the right of the door and of the message box not in it; the hole's alpha 239 and the menu's frame 255 |
| December 2026 | English, Windows CD | Linux | Saved sounds' paths (`phoenixvr.unit.game`): the music saved as `C:\PROGRA~1\DREAMC~1\THEMYS~1\\Level1\tune.wav`; a save whose music began `D:\GAMES\MUMMY\\level1\`, loaded, and the next save's beginning `D:\GAMES\MUMMY\\Level1\`, the file's name as written |
| December 2026 | English, Windows CD | Linux | The step rate, from the longplay recordings: 602 turns slowing in mode 2 followed by phase correlation, their median ratio a frame 0.8125, two steps a frame, 58.6 a second; the turns speeding up at an edge the same ([panorama.md](systems/panorama.md#how-fast-it-steps)). In the window with Frames as the display: the menus, then level 1's hall turned at its left edge, drawn between steps |
| December 2026 | English, Windows CD | Linux | The 36 movies: every frame and sample the same as `game.exe`'s decoders' (`compare.sh`); `4xm-check` decodes them all |
| December 2026 | English, Windows CD | Linux | Level 1's hall drawn every 45°, up and down, with its hot spots (`vr-view --spots`): no seams, upright, the spots on what they're for |
| December 2026 | English, Windows CD | Linux | The viewer looking round level 1's hall in modes 2 and 3: the view turns at the edge and follows the mouse, the pointer over the sphinx names its hot spot; the game's pipe over nothing and hand over the hot spots |
| December 2026 | English, Windows CD | Linux | `files-check`: 429 pictures, 365 sounds and 10 text lists read, none failed; every `display_message` number in the scripts in its level's list |
| December 2026 | English, Windows CD | Linux | Level 1's safe played: its sixteen tiles drawn in its windows, three clicks on the down arrow turning the first from 0 to 9, 8 and 7 |
| December 2026 | English, Windows CD | Linux | Level 1's first message in the hall: the frame in the bottom right, five lines of white text wrapped by words, gone after its six seconds |
| December 2026 | English, Windows CD | Linux | Level 1's inventory: the frame and its buttons over the hall, a click on the bag opening `inventory.vr` with its cells and arrows, a click on the round button closing it |
| December 2026 | English, Windows CD | Linux | Level 1's intro: played at the hall's first visit, to its end into the hall; skipped with the space bar, the hall's message after it |
| December 2026 | English, Windows CD | Linux | The logos, the main menu's six buttons, a new game to the hall; the frame's notebook button opening the general menu, the notebook's entry in black on its paper, the options' box ticked and unticked, Elisabeth's letter with its arrows |
| December 2026 | English, Windows CD | Linux | A game saved in level 1's hall: the save menu's six frames, the slot's picture the hall in its hole with the level and the time; in a new run, the main menu's load menu listing it, the game loaded into the hall as it was, without the intro, the notebook's note kept |
| December 2026 | English, Windows CD | Linux | The whole game in the window under Xvfb, from New Game on the main menu to `Exit_Game` after the credits, in one run: the 1,230 clicks and drags of `playthroughs/level1.txt` to `level5.txt` sent as a player's mouse, from the tool's trace, as above; the movies on the way skipped, the end's and the credits played. Every click found its warp and, but on the frame's bag (a hot spot behind it in one view and not the other), the same hot spot; level 4's fire and salon and level 5's bomb beaten against their gauges in real time; the scripts reporting what they report without a window. Played again by `playthroughs/window.py`, from the logos to the credits without a stop, in about 80 minutes: the same |
| December 2026 | English, Windows CD | Linux | In the window, from saves: level 4's clock, its gear, three hooks and three weights each taken from the inventory and put in, its face opened, and "Help! I am locked in!" on leaving with the key; level 5's griddlers by the mouse, every row marked with the chalk by a drag, then the 46 runs filled with the pencil, solved and back to F1 with "It is obvious!" |
| December 2026 | English, Windows CD | Linux | In the window under Xvfb, with the mouse and keys sent as a player's, from saves the `play` tool made: level 2's slider put right by 50 clicks and the cabinet opened on its key; level 3's torch made and lit in the inventory, the gauge's capsule shown, the view turned by the edges to the wall that opened into the laboratory; level 4's letters' board spelt in full, the gauge draining; the gauge run out in real time to `LoadBack`, its "Sherlock has failed" sign alone on the screen, a click on it back to the main menu; level 5 from G2 with the bomb lit, turned and through the door in its 15 seconds, the end's movies and the credits played, and the window closed by `Exit_Game` |
| December 2026 | English, Windows CD | Linux | The whole game played through without a window (`play` with `playthroughs/level1.txt` to `level5.txt`): level 5's griddlers solved, its machine fed, the game ended by `Exit_Game` after the end's movies |
| December 2026 | English, Windows CD | Linux | Level 4 played through without a window after levels 1 to 3 (`play` with `playthroughs/level1.txt` to `level4.txt`): every puzzle done, the letters' board spelt to `LETTER_VICTORY`, the clock solved, the level ended with the bandage, the ribbon and the cloth |
| December 2026 | English, Windows CD | Linux | Level 3 played through without a window after levels 1 and 2 (`play` with `playthroughs/level1.txt` to `level3.txt`): every puzzle done, the torch lit and put out by the oil lamp, the level ended with the bandage and the ribbon |
| December 2026 | English, Windows CD | Linux | Level 2 played through without a window after level 1 (`play` with `playthroughs/level1.txt` and `level2.txt`): every puzzle done, the level ended with the bandage and the ribbon; the slider's `A` key going to `warp2enigma1.vr` |
| December 2026 | English, Windows CD | Linux | Level 1 played through without a window (`play` with `playthroughs/level1.txt`): every puzzle done, the level ended; pictures taken of the safe set, the seal door, the stove and the inventory, each as it should be |
| December 2026 | English, Windows CD | Linux | The gauge: a save of level 1's hall given a gauge of 20 seconds by hand, loaded from the main menu; the capsule on the screen's right edge, emptying a frame every two seconds |
| December 2026 | English, Windows CD | Linux | `game.exe` run in Reluva's x86 emulator ([research/running.md](research/running.md#what-was-seen)): level 1's safe, a still, with the pointer at 15 places over and beside its keys, the same as Reluva's at every pixel once its pointer was put at the original's place; a save made after the hall's first message was shown, given `&3` in a changed `msgs.txt`, keeping 2 for it, as Reluva's; `logos.lst` changed to have a line in no test and an `[ifand]` left open, both passed over as Reluva now does; two listeners set at once, their events on two frames running, first added first, and the last of a name stopped never run, as in Reluva |

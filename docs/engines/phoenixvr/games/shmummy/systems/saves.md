# The Mystery of the Mummy: saving, loading, and what goes from level to level

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/game.cpp`, `src/engines/phoenixvr/game/panels.cpp`, `src/engines/phoenixvr/formats/save.cpp`, `src/engines/phoenixvr/phoenixvr.cpp` · **Checked against:** game.exe's code; a game saved in level 1 and loaded in Reluva, from the general menu and from a new run's main menu; the recordings' saving menu, its thumbnails against their scenes; game.exe run in Reluva's x86 emulator, its saves and Reluva's loaded by each other · **Confidence:** confirmed unless marked

## Overview

The game keeps a *context*: a level's variables, where the player was,
the view and the options. The levels' scripts write it with
`Save_Context` when a level ends and read it back with `Load_Context`
when one starts. A saved game is that context, written out with
everything else the game holds: the items, the notebook, the sounds and
music, the pointers, the puzzles ([save.md](../formats/save.md)). A load
puts the file back into the context, goes to its level if it's another
one, and lets that level's `Load_Context` put the player back where they
were.

## How it works

### The context

`Save_Context()` (0x412400, 0x40ef50) is passed over while a load is
waiting (0x48c03e). Otherwise it keeps:

- the level, from 0 (engine +0x310 from +0x51c);
- each variable the level's script declares, by name, at its value now,
  −1 for one the interpreter doesn't know. These go into the level's own
  list, made from its declarations when the game starts, a value not
  given −1 (0x406280);
- the options: the messages, the music's and the sounds' volume, the
  filter (0x47cdf0 to 0x47cdfc);
- the warp the general menu was last opened from (+0x3f8 to +0x20c), if
  it has been;
- the view: yaw, pitch and zoom (the renderer's +0x48, +0x4c and +0x50;
  vtable +0x54). A game is saved from the saving menu (0x40f5e0), whose
  warp is a still, and going to a still puts the view at yaw 0, level,
  the zoom kept (0x438d1f): so a saved game keeps that view and the
  room's zoom, not the way the player was looking, and loads facing
  yaw 0. The room's own view is only in the engine's way back
  (0x438cd8), which isn't saved. At a level's end, `LoadBack.vr` is a
  still too.

`Load_Context()` (0x412440, 0x40f0c0) does something only in the level a
game was loaded for, while the load waits. In this order it:

1. sets each of that level's variables kept at 0 or more;
2. sets the options back, and `MUSIC` to the music's volume × 100; the
   volumes are those of the sounds and music played from then on
   (0x40f176, 0x40f186), though their sliders are never shown;
3. sets the filter, and the pointers and the sprite carried (0x40e030);
4. goes to the warp kept, and looks the way kept (events 3 and 4);
5. gives the level's messages their times left, if the level has as many
   messages as were saved;
6. plays the sounds and music that were playing (events 10 and 11),
   after the events waiting: a load from the general menu goes back to
   the room under it first, and what that room's test −1 plays over and
   over is stopped by them. Run, level 4's `warpccd` started
   `scorpion.wav` on the way and the save after had only the saved
   music ([research/running.md](../research/running.md#what-was-seen));
7. sets the gauge back, its time counted from then ([timers.md](timers.md#the-gauge));
8. ends the wait, and sets `MUSIC_TYPE` and `LOADMODE` to 1.

Every level's first warp runs `load_context()` and then, only if
`LOADMODE` is still 0, goes to the level's first room: a load stays at its
own warp. In level 1 that's `warp_black.vr` going to `warpaa.vr`.

### A level's end

Each level ends at its `LoadBack.vr`, which runs `display(0)`,
`save_context()` and `end()`. Once the level's script has ended (0x40b6ad),
and unless a game has just been loaded (0x47b6ff):

- **the letters' values** (the table at 0x47b950, value +0x80) are set to
  −1, and then each to the value the level's context kept for the variable
  of its name. `Load_Letters` sets each letter's variable that is at 0 or
  more (0x412650). This is how the letters had in one level are still had
  in the next;
- the items shown are taken out, all but the three kept (0x41eb40), and
  every item not shown let go (0x41ecf2);
- the notebook is emptied (0x42cb60): its notes are the level's messages;
- the gauge is hidden and the timers let go (0x401ad7), and the puzzles
  let go (0x401b40) ([puzzles.md](puzzles.md)).

Then the sounds played over and over and the music are stopped, and the
next level starts.

### Saving

Saving is only possible from the general menu, which only the frame's
notebook button opens in a level. That button keeps the warp the player is
in and a picture of the screen, made 135 x 120 (0x427d00, 0x40b910).
The main menu's save button does nothing.

### The screen's picture

0x40b910 takes the picture from Windows, not from the game's own
drawing: the whole display's (`GetDC(0)`, its size by `GetDeviceCaps`)
copied by `BitBlt` and read back by `GetDIBits` as 24-bit, bottom row
first (0x407ee0), then turned top row first (0x435710). The engine's
screen is 640 x 480 (0x43843a), and the recordings of the original are
of the whole display at that size, so the display is the frame last
shown, its pointer on it *(inferred)*.

0x435ce0 makes it 135 x 120 by averaging blocks. A block is the
display's width over 135 by its height over 120, each rounded down:
4 x 4, from the top left. So each pixel is the average of 16, rounded
down, and the display's last 100 columns (540 to 639) are in no block:
the picture is the left 540 x 480 of the screen, squeezed. The new
picture has alpha, the display's picture none, and the alpha sum isn't
divided for one without: it starts at 255 and adds 255 for each of the
16 pixels, 4335, kept in a byte as 239. The slots' pictures being drawn
by their alpha as the game's sprites are, the menu shows a little
through the screen's part.

On a 16-bit display, Windows' copy widens each 5-6-5 channel to 8 bits
by repeating its top bits after it (red 5 bits *r* as *r* << 3 | *r* >>
2), as the game's own colours are shown, not with zeros. That was
measured in the recordings of the original, on the machine they were
made on: five saves' thumbnails, in the saving menu, against the frame
each was taken from, the one before the general menu opened (the
sixth's slot holds a save not recorded). The recording's colours were
first set against the menu's own picture, decoded as the game decodes
it: 0.99 to 0.995 times the game's, within a level. Each scene was then
put through the game's whole way, the 4 x 4 averages, the TGA's dither
back to 5-6-5 (0x458630) and the slot's drawing at alpha 239 (0x442c80),
once each way. In the two bright scenes red came to 91.5 and 86.2 by
repeating, 89.0 and 83.9 with zeros, and 91.5 and 86.1 were seen; every
channel of the five was as near or nearer the repeated. Drawn without
the alpha, every channel came 3 to 11 levels too bright.

The saving menu (panel 6, 0x432300) and the loading menu (panel 5,
0x432ea0) share a base (0x431120) and `Load_Menu.vr`:

| Part | Middle | Each way | What it does |
|---|---|---|---|
| six slots | (222, 85), (418, 85), (224, 237), (420, 238), (220, 395), (417, 398) | 67 x 60 | a slot's game, by its picture |
| `b_back2` | (561, 415) | 32 x 26 | the menu taken away (0x4292d0) |
| `close` | (320, 300) | 20 x 20 | the same; it has no picture |

Each time a menu is shown, its slots are read from the folder: a slot
with a good `Slot<n>.sav` header has a game, and is drawn with its
`Slot<n>.tga` (0x431bf0, 0x431fb0). The empty slot's picture
`SlotEmpty.tga` and the frame drawn round each slot not pointed at,
`BoxEmpty0.tga` to `BoxEmpty5.tga`, are not in the English release. The
game's attempts to load them fail, and nothing is drawn there.

A slot takes the mouse each frame (0x432110), as the menus' buttons
do ([menus.md](menus.md#the-buttons)) but for one thing: held over it,
it's pressed, wherever the press began; let go over it while pressed,
it's clicked; held off it, the press is lost, but let go off it, it's
kept, and clicks when the pointer next comes over it. The press itself
goes on to the menu's hot spots, which aren't under the slots.

A click on a slot in the saving menu saves there at once if the slot is
empty. If it has a game, the menu first asks "Do you want to save the
game?" (the `winmsgs.txt` box, 0x40c750, [menus.md](menus.md#the-general-menu-panel-3)),
the slot kept for its OK (0x432e60). The save (0x432a80):

1. names the game `User<k>`, *k* its place among the games listed, and
   `Slot<n>`, with the local time;
2. makes the picture (0x436ae0). For each pixel of the screen's, the
   menu's own picture under it (`LoadMenuClear.tga`, the slot's top left at
   its middle less 67 and 60) is averaged over its four bytes. At 70 or
   less the screen's pixel is kept; at 110 or more the menu's; in between,
   the menu's part is (average − 70) / 40. So the screen shows only
   through the slot's dark hole;
3. writes on it, in white in `Courier9_17` (9 x 17), "Level *n*
   *month*/*day*/*year* *hh*:*mm*", the level from 1, from (20, 35)
   (0x405690). The text is wrapped as the messages' is, so it takes three
   lines;
4. writes `Slot<n>.tga` and then `Slot<n>.sav` (0x4326f0), first putting
   the item in the hand back (0x422260) and taking the context afresh
   (0x40ef50, whatever is waiting).

The menu stays open.

### The sounds' paths

A sound played over and over and the music are kept by their path,
`%s\%s\%s` (0x47dc8c): the game's root (0x48b9d4), the level's name
(`Level1` to `Level5`, 0x47dae8) and the file as the script names it
(0x413270, 0x413530). That path is what's opened, what's saved, and
how a sound is found again: `Sh_Play_Sound` doesn't start one already
in the list, comparing all of its path with `_stricmp` (0x411a9d), and
a load plays each saved one by its path as written (0x40e29b to
0x40e2d3).

The root, with sh.ini's `install=2` as the English release has it
(0x408b05, 0x408b18), is `game.exe`'s own folder: its path from
`GetModuleFileNameA`, cut after its last `\` (0x4082ab to 0x4082e4),
then made short by `GetShortPathNameA` (0x4082fd). It ends in `\`, so the
path has `\\` before the level. The release's installer puts the game
in `C:\Program Files\Dreamcatcher\The Mystery of the Mummy\` (its
`Setup\shremove.hst` lists every folder it made there), which in short
names is `C:\PROGRA~1\DREAMC~1\THEMYS~1\` where nothing else there
begins the same *(inferred)*: so a sound is saved as
`C:\PROGRA~1\DREAMC~1\THEMYS~1\\Level1\<file>`.

A save so holds the folder of the game that wrote it. Loaded by a game
in another folder, its sounds aren't found to play, and the scripts'
starting them again doesn't find them in the list, so adds them anew.
No path works wherever the game is: one without the root (`Level1\<file>`)
would be opened from the current folder at the load, but
`SH_Play_Sound` and `SH_Stop_Sound` both build the root's path
(`%s\%s\%s`, 0x413270, 0x413360) and match the whole of it, so the
sound would be started again beside itself and never stopped; level 5's
`electric.wav`, `fire.wav` and `magnet.wav` are stopped so.

### Loading

A click on a slot with a game in the loading menu asks "Load game?";
on an empty one it does nothing (0x433630). With OK (0x433290, 0x4103d0):

1. the file is read: the items, the notebook, the puzzles and the
   torches at once,
   the rest into the context;
2. the loading menu and the one under it are taken away, the load set
   waiting, and the next level's end told not to reset anything;
3. by the level saved *S* and the one being played *L* (0x41141d):
   - **S = L:** `Load_Context` at once;
   - **from the main menu** (*L* < 0): on to `LoadBack.vr`, whose
     `End_Script` ends the menu's script, and the game starts level *S*
     (engine +0x51c);
   - **from another level:** on to that level's `LoadBack.vr`, *L* set to
     *S* − 1. Its `save_context()` is passed over and its `end()` ends the
     level; the level's end keeps the loaded items, and the game goes on to
     *S*. Its first warp's `load_context()` does the rest.

## In Reluva

`src/engines/phoenixvr/game/game.cpp` gives `Save_Context` and
`Load_Context`, keeps the context and each level's variables, and does a
level's end (`Game::endLevel`), saving (`Game::save`) and loading
(`Game::load`) as above. `src/engines/phoenixvr/game/panels.cpp` has the
two menus' buttons and slots. The files go in the folder Reluva keeps for
the game (its `savePath`), by choice, as for Reluva's other games; the
original keeps them in `C:\TMOTM\data\` on Windows NT, else in the
program's `data\` (0x408380). Files from the original game can be copied
there, and Reluva's can be copied to it. A loaded game's volumes are
kept, for the sounds to come and the next save, and so is the folder its
sounds' paths begin with, for the next save to begin them the same.
The view saved is the saving menu's, as the original's: going to a
still sets it straight on, the zoom kept (`Game::goTo`). Not as the
original:

- the second kind's items, which this game never makes, are read as
  plain items;
- a sound's path starts with a Windows folder Reluva doesn't have:
  the game's own ([above](#the-sounds-paths)). Reluva writes the one
  the player gives ([below](#the-original-games-folder)); else the
  English release's, as its installer puts it, or the one a game loaded
  had. Read, only its file name is used, the level being the one loaded;
- the screen's picture is Reluva's drawing of the frame, not a copy of
  the display; in 16-bit colour that's the same, its 5-6-5 widened as
  Windows' was;
- a damaged save isn't loaded. The original is known to check only a
  save's header (0x4332e2); Reluva reads the whole file first, and
  refuses one cut short, one with a value no save has
  ([save.md](../formats/save.md#in-reluva)), and one whose level or warp
  isn't there. The game goes on as it was, with a message in the loading
  menu. The launcher's Continue Game doesn't list a damaged save; it does
  list one whose level or warp isn't there, and says so when it's chosen.
  A slot's picture isn't shown if it's larger than the screen, or if the
  name in the save leads out of the saves' folder.

### The original game's folder

The setting **Original Game's Folder** (`original_folder`, one of the
game's settings in the launcher) is where the player's own copy of the
original is on Windows: its folder, as `D:\Games\Mummy`, or its
`game.exe`. Set, every save Reluva writes starts its sounds' paths with
it, so that copy finds them when the save is copied to its `data\`
folder (`C:\TMOTM\data\` on Windows NT) and loaded: it plays the sounds
playing when the game was saved, and the scripts' starting and stopping
them find them. A game loaded in Reluva doesn't change it. Left empty,
the paths start as above, with the installer's folder or a loaded game's.

The folder is written as `game.exe` takes its own, in short names
(`Game::setOriginalFolder`, `shortWindowsFolder`): a name that's
already short (eight characters at most, a dot and three) is kept as
typed, and a longer one is made as Windows makes the first short name
for it, `Program Files` as `PROGRA~1` *(inferred)*. Where two names in
one folder begin the same, Windows numbers them `~1`, `~2`, by the order
they were made, which Reluva can't know: typed in short names, as
`dir /x` on Windows lists them, the folder is kept exactly.

**If the original is moved,** to another folder or another drive:

- the setting is changed to its new folder, and the saves Reluva writes
  from then on are for it;
- saves already written, by Reluva or by the original, still name the
  old folder: in the moved original they load, but their sounds are
  silent until the scripts start them again, and the old entries stay
  in the list. Each is made right by loading it in Reluva, with the new
  folder set, and saving it again (Reluva reads only the file names);
- saves the moved original makes itself name its new folder; loaded in
  Reluva they work as any other, and with the setting left empty Reluva
  takes their folder up for its next saves.

Nothing needs changing if only Reluva's copy of the game is moved: the
paths are the original's, not Reluva's.

Seen running, the original in Reluva's x86 emulator installed at
`C:\Install\`: a save of Reluva's in level 4's cellar, the scorpion's
sound and the music playing, loaded there. Saved with the installer's
folder, both paths were missing and the music stayed silent; saved
with the setting `C:\Install`, both were found and played
([research/running.md](../research/running.md#what-was-seen)).

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#saving-and-loading)),
  its imports named from its import table; the levels' scripts; the
recordings of the original, for the save's picture; the
  release's `Setup\shremove.hst`, its uninstaller's list of what it
  made.
- **How it was checked:** in Reluva: a new game to level 1's hall, the
  general menu's save menu, a game saved in the first slot, its picture
  the hall in the slot's hole with "Level 1", the date and the time on it.
  Then a new run: the main menu's load menu listing it, the game loaded
  straight into the hall looking the way it was, without the intro, and
  the notebook's note with its first time. The unit tests
  (`phoenixvr.unit.game`, `phoenixvr.unit.save`): a save from the general
  menu and the file it writes; a load in the same level, from another
  level and from the main menu, each asking first; a game not written
  over with Cancel; the letters and the three items kept at a level's
  end; damaged saves refused, the game left as it was. `game.exe` run in
  Reluva's x86 emulator
  ([research/running.md](../research/running.md)): a game saved in level
  1's hall, the file the same as Reluva's to the byte but for the three
  bytes the game leaves unset, the sounds' folder (the original's own,
  `C:\Install\`) and the note's time; the picture's blend with the menu
  and its caption the same at every pixel; each game loaded by the other,
  the hall and the frame the same but for the pointer.

## Open questions

- Whether other machines' Windows widened 5-6-5 as the recordings' did:
  it's the display driver's and Windows' doing, not the game's. Run in
  Reluva's x86 emulator, whose `GetDIBits` widens by rounding
  ([research/running.md](../research/running.md)), the original's picture
  differs from Reluva's by 1 in a channel at a quarter of its pixels,
  all where the screen alone shows.
- What an empty slot and the frame round a slot looked like, their
  pictures missing from the release.

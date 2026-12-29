# Scooby-Doo! Jinx at the Sphinx: the menus

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scenes.cpp`, `src/engines/scoobydoo/game/screens.cpp`, `src/engines/scoobydoo/pages/scene_page.cpp` · **Checked against:** `Scooby.exe`'s code and the GSP CD's `Mummy.mms` · **Confidence:** from the code unless marked

## Overview

Five places are the game's menus, screens of buttons with no gang in
them:

| Place | Screen | Record | Made by |
|---|---|---|---|
| 3 | The level screen, *Please Choose Your Level of Difficulty* | `theLevelScene` | 0x44e330 |
| 4 | The *Quit?* screen, with Scooby | `theQuitScene` | 0x455a60 |
| 5 | Sign In | `theSignInScene` | 0x44e870 |
| 8 | The main menu | `theMainMenuScene` | 0x450bb0 |
| 9 | The Sound screen | `theSoundScene` | 0x45a840 |

The stage makes each as it makes any place, from its table at 0x403d30.
Their records' fields are in
[mms-classes.md](../formats/mms-classes.md#signinscene-56-bytes-1-entry).
The toolbar's main menu button leads to place 8
([scripts.md](scripts.md#the-main-menu-button)); the title leads to
place 5
([mms-classes.md](../formats/mms-classes.md#scenetitlescreen-10-bytes-1-entry)).

## How it works

Every menu's buttons are `ThreeStateButton`s, as the other screens'
are ([screens.md](screens.md#buttons)).

Several buttons say a line and go on only once it ends: the scene plays
it on its own channel and moves to its `WaitForSoundToFinishState`,
which goes to the place given when the channel says it has ended, or
on Escape (0x435140, 0x434c1a, 0x43fe80).

### The main menu

Its buttons (0x450af0, its table at 0x450ba0):

| Button | What it does |
|---|---|
| 0, Play | Back to the place in variable 2 |
| 1, Quit | Place 4, the *Quit?* screen |
| 2, New Mystery | Place 5, Sign In |
| 3, Sound | Place 9, the Sound screen |

The pointer coming over New Mystery says 498, `MainMenu_NewMystery`,
and over Sound 499, `MainMenu_Sound` (0x44e600, 0x44e610).

### The level screen

The pointer coming over a level, button 0, 1 or 2, says its name: 497
`Level_Spooky`, 495 `Level_Spookier` or 496 `Level_Spooktacular`
(0x44e600 to 0x44e620). A click on one (0x44e270):

1. puts its number in variable 3, the level;
2. hides the cursor (0x43cb30);
3. sets up the mystery: the game state's slot 3, 0x4013e0
   ([the clues](scripts.md#clues-and-the-finale));
4. writes the save (0x43ced0);
5. goes to the place the stage's slot 0x78 gives, 12, the camp
   (0x403f70), whose first arrival plays the opening film.

### The Sound screen

Three sliders, each from 0 to 1,024 (0x4334a0, 0x45aa17), set
variables 4, 5 and 6:

- **Music**, variable 4, sets the music's volume at once (0x45ade0,
  0x43d820).
- **Dialog**, variable 5, says 497 `Level_Spooky` at the new volume
  (0x45ae20).
- **Sound Effects**, variable 6, plays 1243 `RGbuttonHit.AIF`
  (0x45ae70).

Each slider's record gives its track's ends and its knob's picture,
1834 `SOscarabSlider` (0x433150). Only the knob takes the mouse
(0x433216, 0x441230), with a handler of three steps (0x4412b0), each
calling the slider (0x4333e0, 0x433420, 0x433480) *(from the code)*:

- **A press** keeps how far the knob's point is from the pointer, so the
  knob moves with the pointer from where it was taken hold of, without
  jumping under it.
- **Moving, the button held,** puts the knob at the pointer's x plus
  that, on the track's line, kept between its ends, and tells the
  slider's first call back.
- **Letting go** tells its second.

The Music slider is given its call back as the first, so the music's
volume follows the knob; Dialog's and Sound Effects' are given theirs
as the second, so they are set, and sound, only as the knob is let go
(0x45a938, 0x45aa47, 0x45ab88). Like any picture's, the knob's handler
hears the mouse only while the pointer is on it (0x40d4e6). Unlike a
button's, it does nothing as the pointer goes off it (its slot 4,
0x4412a0), so it isn't let go: a knob let go off it is let go the next
time the pointer comes over it with the button up *(from the code)*. The jar, its one button, goes back to
the main menu (0x45a7f2). What the volumes do to the
sound is in [running.md](running.md#scoobyini-and-the-sound-screen).

### The Quit screen

Scooby, `QUITscooby` at depth 201, waits in his part 2 (0x455c91). Until
an answer is clicked, his part follows the pointer: 146 over Yes, 145
over No, 2 off both (0x455e40 to 0x455e80).

A click on Yes plays his part 147, and on No 148 (0x455920). Each part
ends in a cue, 10 with value 0, at frames 36 and 69 *(confirmed)*. The
scene hangs what the answer does on his animation (0x455ea0):

- **Yes:** the save is written (0x43ced0) and the game goes to the
  record's place, 50, `SCENE_EXIT_GAME` (0x455de0).
- **No:** back to the place in the stage's +0x188, the one the menu was
  come to from (0x455e10).

The answer is done at the part's cue, as the hosted game's timing
showed: Sign In came back 1.95 to 2.2 s after No's click was let go,
and after Yes Scooby was still moving 1.1 s on and the game ended at
1.4 s *(confirmed)*. The callback is kept on Scooby's animation under a
number, the scene's +8, 0 (0x4023f0, 0x406290). Cue 10's value is the
number it is told to (0x406f02 to 0x406f17, 0x4072e0), so the cue with
value 0 is the one: the callback is put on a queue that the program
runs from its main loop (0x422d90). In the hosted game the No handler
ran at the cue, from that queue, with 0 as both the number kept and the
number told *(confirmed)*.

### Sign In

On coming in, the screen says 958, `SignIn_Intro` (0x44ece7). Its
music, 1144 `GameCenter.aif`, starts only at the run's first Sign In
([mms-classes.md](../formats/mms-classes.md#signinscene-56-bytes-1-entry)).

**The name** is a list of letters by their numbers, at most 10, drawn in
`theSignInScrollFont` from 219, 111 (0x44e6e0, 0x432330). Each letter is
drawn after the one before, by its picture's width (0x432440)
*(confirmed)*: a name typed in the hosted game matched the viewer's
pixel for pixel. `theLetterMap` gives each character its letter: a to z are
6 to 31, 0 to 9 32 to 41, and the space 42. Each record's character is
the same in both its bytes, `aa` for a *(confirmed)*.
These are the only words drawn with the game's own letters, so a
translation has none of them to change
([translation.md](translation.md#in-reluva)).

The buttons (0x44f9d0, its table at 0x44fbb4):

| Button | What it does |
|---|---|
| 0, Play | Play, below |
| 1, Quit | Says 961 `SignIn_ButtonQuit`, then place 4 |
| 2, 3 | The scroll's arrows, up and down |
| 4 | Rubs out the last letter |
| 5 | Adds a space, after a letter only; the length isn't checked, so a name can reach 11 |
| 6 to 41 | The letters: each adds itself, after a letter, while the name is shorter than 10 |

A click on 4, 5 or a letter also plays 1286 `SignInClick.AIF`, takes
away the scroll's choice, and starts the idle wait again
(0x44fa0e to 0x44fa4b).

**The scroll** lists the saved players, four rows of
`SelectableTextDisplay`s. It keeps the first row shown and the row
chosen, or none (0x44f840):

- Up moves the choice up a row; with none, or at the top row, it
  scrolls up a row instead. Down does the same downwards (0x44fa87,
  0x44faf8).
- An arrow is off where it can take the choice no further: up at the
  first player, down at the last (0x44f860).
- A row chosen is drawn in `theSignInScrollHighlightFont`, over its
  bar picture, 1632 to 1635.
- Two handlers take a row: 0x44fbd0 chooses it, on a press, and
  0x44fc60 chooses it and plays, on a double click (0x434900).

**Play** (0x44ee70):

1. writes the save of the player now playing (0x43ced0);
2. takes the chosen player's name, or else the one typed;
3. if a saved player has that name (0x450010), loads their save
   (0x43cf80), sets the music's volume from its variable 4, says 956
   `SignIn_ButtonPlay` and goes to their variable 2's place;
4. else, with no name typed, says 959 `SignIn_NamePrompt`, unless a line
   is being said;
5. else turns the letters into characters, makes the new save
   (0x43cc70), says 956 and goes to place 3, the level screen.

**Idle** for 30,000 ms (0x44ed03), the screen says a prompt and waits
again (0x44fd10):

- with a name typed, 957 `SignIn_DonePrompt`;
- else it draws 0 or 1: 0 says 959; 1 says 960 `SignIn_ShaggySavedGame`
  if there are saved players, or else 958.

## In Reluva

`readMainMenu()`, `readLevelScreen()`, `readSoundScreen()`,
`readQuitScreen()` and `readSignInScreen()` read the five screens.
`MainMenuPlayer`, `LevelPlayer`, `SoundPlayer`, `QuitPlayer` and
`SignInPlayer` play them, keeping the variables in the scene player
they are opened from.

`setUpMystery()` (`src/engines/scoobydoo/game/progress.cpp`) sets up
the mystery as the level screen does, by draws of its own. The players
ask for their saves to be written, made, loaded or deleted, and
whoever plays them does it.

On the viewer's Scenes page, the toolbar's main menu button opens the
main menu, and each menu's buttons open the next. Each scene it opens
puts its place in variable 2, so Play goes back to it. The level screen
writes the save and goes on to the camp's scene; Yes on the *Quit?*
screen writes it, and goes to place 50, where the page stops as the
program ends.

The saves are the hosted game's: those in the save folder under the
launcher's save path for the game, `My Documents\The Learning
Company\Jinx At The Sphinx`, so a player made in one plays on in the
other ([sav.md](../formats/sav.md#in-reluva)). The scroll lists the
players whose saves read, by name. The game itself keeps the order
`FindFirstFileA` gives: it walks the folder (0x429cc0) and adds each
save at the end of its list, with no sort (0x43d650, 0x43d59c). With
the host's search made to give the names backwards, the hosted game's
scroll listed ZED, BOB, AMY *(confirmed)*. NTFS gives the names in
order, as the host does, so saves made as zed, amy and bob list AMY,
BOB, ZED. A FAT drive gives the folder's own order, that of the saves'
entries in it: the order they were made, unless a deleted file's
entry was taken again *(published)*. There the original would list
them so, where Reluva lists them by name. Play loads the one chosen and goes to
their place, or makes a new save for the name typed. Without a save
folder, as in `reluva-tool scoobydoo page` without `-saves`, the
scroll lists no one and the saves are only noted. A press on a row's
bar chooses it, and a double click on it, two presses within 500 ms
and 4 pixels, chooses it and plays. The rows' handler (0x434900) calls
the choosing handler, 0x44fbd0, on a press, and 0x44fc60, which also
plays, on the message for a double click, as the game turns its
messages into events (0x410ea0, its table at 0x410ee4). In the hosted
game a double click on a player played, and a second click 3 s after
the first didn't *(confirmed)*. The time and distance are Windows'
defaults *(published)*. Backspace, the game's Escape, ends the wait for Play's or
Quit's line.

The page takes the mouse button going down and up, so the buttons show
their held pictures and click as they are let go, and the sliders'
knobs are dragged. The knob is drawn with its corner at the track's
point for the value, as the record gives that point for its picture
(0x4332ee): the hosted Sound screen matched the viewer's, but for the
pointer *(confirmed)*. The volumes reach the mixer as (*v* / 1,024)^5/3 of its
full volume, the curve DirectSound was seen given
([running.md](running.md#scoobyini-and-the-sound-screen)) *(inferred)*:
Music the scene's music, as its slider moves; Dialog the lines; Sound
Effects the screens' sounds and the cursors'; and each film's tracks
by their numbers, as the game sets them
([formats/mmf.md](../formats/mmf.md#the-sound)).

## Sources and checks

- **The code:** the five screens' makers and click handlers at the
  addresses above. The name's editor (0x44e6e0), the scroll (0x44f810
  to 0x44f9a0), Play (0x44ee70) and the idle handler (0x44fd10). The
  stage's slot 0x78 (0x403f70), from the `MummyStage` vtable.
- **The data:** the screens' records in `Mummy.mms`, read with
  `mms-dump`, and `QUITscooby` read with `mms-animation`.
- **Drawn from the CD's files:** each screen, by a test program on
  `GameData`. The main menu says 498 and 499 with the pointer over New
  Mystery and Sound. The level screen says 495 over Spookier, and a
  click sets variable 3 to 1 and goes to place 12. The Sound screen's
  knobs sit on their tracks for 800, 512 and 200. Scooby on the
  *Quit?* screen says 396 for No, and goes back. Sign In lists a saved
  `fred`, shows the bar behind it once chosen, and Play goes to its
  place; a name typed shows by the ankh, and Play makes its save and
  goes to place 3. On the viewer's Scenes page, VELMA typed and
  *Spookier* made her save, with the mystery set up; quit from the
  camp and signed in again, she came back there with no film, and the
  hosted game loaded the same save.
- **The hosted game,** run by `reluva-tool scoobydoo play` with
  clicks, keys and shots: a name typed at Sign In and the Sound screen
  at 921, 1,024 and 1,024, set against the viewer's; three saves listed,
  and listed again with the host's search giving them backwards;
  a click, a second click 3 s on, and a double click on a row; and
  *Quit?* answered No and Yes, with shots each 0.125 s.
- **Unit tests:** `scoobydoo.unit.scripts`, case *menus*, on scripts
  built in the test.

## Open questions

None.

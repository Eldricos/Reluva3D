# Scooby-Doo! Jinx at the Sphinx: the board, the diary and the map

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scenes.cpp`, `src/engines/scoobydoo/game/screens.cpp`, `src/engines/scoobydoo/pages/scene_page.cpp` · **Checked against:** `Scooby.exe`'s code, the GSP CD's `Mummy.mms`, and recordings of the original · **Confidence:** from the code unless marked

## Overview

Three places are screens with no gang in them:

- **The Suspects and Clues board,** place 10, opened by the toolbar's
  *Wanted* poster (toolbar button 3). It shows the suspects met and the
  clues found.
- **The diary,** place 11, opened by the toolbar's diary (button 8),
  once Daphne has read it ([the toolbar](scripts.md#the-toolbar)).
- **The large map,** place 38, opened at the dig site by the map item.

The stage makes each as it makes any place: the factory 0x4027c0, with
its table at 0x403d30, makes `SceneSuspectsAndClues` for place 10 at
0x40364a, `SceneDiary` for place 11 at 0x403690, and `SceneMap` for
place 38 at 0x4036fc. All three set the game's default cursor to 100,
the arrow. Their destructors set it back to 3, none (0x45e1a9, 0x45e561,
0x449ed5, 0x44a0d0).

## How it works

### Buttons

The three screens' buttons are `ThreeStateButton`s, 26 bytes each, read
at 0x43871e:

| Offset | Size | What it is |
|---|---|---|
| 0 | 4 | Its id, which the screen's click handler is given |
| 4 | 2 | Its depth |
| 6 | 2, 2 | Its point |
| 10 | 2, 2 | Its picture while the pointer is off it, or 65535 for none |
| 14 | 2, 2 | Its picture while it is held down |
| 18 | 2, 2 | Its picture while the pointer is over it |
| 22 | 4 | The cursor shown over it |

The button keeps its three pictures by state, 0 off, 1 over and 2 held
(0x431d30). Setting a state draws that state's picture (0x431fd0). The
mouse code puts the button in state 1 as the pointer comes over it, and
in state 2 while it is held. A click is taken when the button is let go
over it. Going off the button puts it back in state 0 (0x434712 to
0x434790). Its handler (0x4346d0) keeps a flag, set by a press on it
(the event's bit 2), and shows state 2 while the button is held (bit 1)
with the flag set. A release with the flag set clears it, and clicks if
the point is still on the button. Going off the button clears the flag
too (0x4346b0), so a button pressed, left and come back to with the
mouse button still down shows state 1 and doesn't click as it is let go
*(from the code)*.

A screen can turn a button off (0x4117d0, 0x40a6e0). That passes to
the button's picture (0x424a40, 0x424b60, its +0xc), which is then
neither drawn nor hit: both the drawing and the hit test skip it
(0x41064d, 0x41049d). The button's mouse handler is on that picture
(0x431dfa), so an off button takes no click, nor the release of a
press made before it was turned off: its held flag at +0x1c stays set
(0x4346d0). That can't happen on these screens, which turn buttons off
only as they or their states are set up, before any press: the board
as it opens (0x45d520 to 0x45e359), the map by the flagstone marked
(0x44a7f0) *(from the code)*.

### What a click on a screen is on

A screen's pictures are kept in order of depth (0x42b3d0, 0x4103c0).
The hit test goes through them from the front (0x4103e0) and stops at
the first picture the point is on, at a pixel not wholly clear
(0x424b10, 0x4250e7). If that picture has a mouse handler, the click is
its own; if it hasn't, the click goes nowhere (0x412a00, 0x412a40,
0x40d53f). The sort is a merge sort (0x42b400) whose test is that
the first picture's depth is below the second's (0x4103c0), so the list
runs from the shallowest to the deepest. The screen is drawn from the
head of the list (0x4105b0), so the deepest is drawn last, in front, and
the hit test goes from the tail (0x4103e0) *(from the code)*. It agrees
with what is drawn: the diary's edge at depth 301 shows over its book at
201.

A button with no pictures, as the diary's and the map's button 0, would
never be hit (0x425040). But both screens give theirs a picture: the
place left behind, at half its brightness, as all three of its pictures
(0x449f92, 0x449f99; 0x44a2ae to 0x44a31a). It is at 0, 0 and depth 0,
behind everything, over the whole screen. A click anywhere nothing else
is on closes the screen. The book's layers have no mouse handler: the
diary never gives them one (0x406440 isn't called), so a click on the
book does nothing *(from the code)*. The map's picture has a handler
whose click does nothing (0x42f950, 0x434310), so a click on the map
does nothing either. The 100 it is made with is its cursor, the arrow
(0x431890, 0x434240, 0x4341b0). Its -1 is its help line, none: a
`PictureMolecule` keeps the line at its +0x18 (0x4318b3), as a picture
object's record gives it, and tells its mouse handler only whether it
has one (0x4318dc), which in help mode shows 160 over it if so and 101
if not (0x4343ac). So the map shows 101 in help mode. Nothing else
reads the +0x18 *(from the code)*.

### The Escape key

The game turns a key pressed into a command by a table at 0x4a4b50,
each entry a key, whether Shift and Ctrl are held, and the command
(0x410f50). Escape, with neither held, is command 5 (0x4a4b68). It goes
to the scene shown (0x420060, 0x4306e0). The diary and the map go back
on it (0x44a190, 0x44a650). The board passes it to its state's slot 3,
which does nothing (0x404410) *(from the code)*. No other code makes a
command 5.

### What stays from the place left

These screens have no toolbar. A place's toolbar is its scene's own,
made from its record (0x43606e), and the place's scene is deleted as
the screen's is made (0x430700). The screens' states take only their
buttons' clicks (0x449bc0, 0x44a1d0, 0x45d2c0). So the toolbar under
the diary and the map is only part of the place's picture, and the
board, which covers the whole screen, shows none, as the recording
shows *(from the code)*. Help mode can't be started on them, as it is
started only from the toolbar, and it doesn't carry in, as the place's
scene goes *(inferred)*.

The place's music plays on under them. The game has one music channel,
changed only as a place's scene asks for its music (0x43cb90, 0x4356f2,
0x436990), and none of the three asks. So the board's 1144 is never
played. Coming back to the place asks for the music already playing,
which goes on (0x43cbab) *(from the code)*.

### The Suspects and Clues board

The board is `theSuspectsAndCluesScene`, a `SuspectsAndCluesScene` of
one 32-byte record:

| Offset | What it is |
|---|---|
| 0 | Its background, 39 in `Mummy.MMP`, `BKGD_SuspectsChooser`: the counter, the post and the five suspects' shadows (0x45d621) |
| 4 | 1144 in `Mummy.MMA`, `GameCenter.aif`, music, which the board never reads |
| 8 | The line said on coming in, 676, `SCshaggySusClues` (0x45e427) |
| 12 | The line said in its place once flag 72 is set, 165 (0x45e2c4) |
| 16 | Its buttons, `theSuspectAndCluesButtons` |
| 20 | Its idle lines, `theSuspectAndCluesRegularTimeouts`: 675, `SCshaggyDone` (0x45e461) |
| 24 | Its idle lines once flag 72 is set: 166 and 167 (0x45e2fe) |
| 28 | How long it waits before an idle line: 30,000 ms (0x45e4ca) |

Its twelve buttons:

- **Button 0:** the jar at 587, 422, at depth 301 (picture 1454 in
  `HD.MMP`, and 1453 when the pointer is over it), with cursor 152.
- **Buttons 1 to 5:** the posters, at depth 201.
- **Buttons 6 to 10:** the five clue slots over the counter's tags, 1 to 5,
  at 1, 98, 190, 288 and 382 across and 147 down.
- **Button 11:** the treasure's slot on the *Final Clue* post, at 492, 109.

All but the jar have cursor 159, the paw. The slots have no pictures of
their own.

The suspects are `SuspectInformation`s listed in `theSuspects`. Each
holds the suspect's number, the button of its poster, and the line said
when the poster is clicked (0x45e835):

| Suspect | Poster | Line |
|---|---|---|
| 0, Helmut | Button 1, at 135, 23 | 160 |
| 1, Starry Skies | Button 2, at 9, 23 | 158 |
| 2, Ishmael | Button 3, at 519, 33 | 156 |
| 3, Joseph | Button 4, at 403, 24 | 164 |
| 4, the Turnbuckles | Button 5, at 244, 13 | 162 |

Each clue, a `ClueInformation` ([clues](scripts.md#clues-and-the-finale)), holds:

- **At 8, 12 and 16:** its pictures as a button's (0x45daab). Every clue
  has the same picture three times.
- **At 20:** its text, a `Picture` at 121, 413 and depth 201, on the
  scroll.
- **At 24:** the line said when it is clicked (0x45e851).

As the board opens (0x45d520):

- **The posters:** a suspect's poster is shown once its flag, 73 to 77
  for suspects 0 to 4, is set. Until then it is turned off and the
  background's shadow shows (0x45d6eb to 0x45d89c).
- **The clues:** each clue's number is matched against variables 9 to
  14 in turn, and the first that holds puts it in that slot, 0 to 5
  (0x45d919 to 0x45d9f5). A slot is shown, with its clue's pictures,
  once its flag, 67 to 72, is set (0x45da82 to 0x45dd96). Slot 5 is the
  treasure's clue, on the post.
- **Flag 72 set:** the board is the finale's. The jar is turned off
  (0x45e34e), and line 165 and the final idle lines are said in place of
  the others.
- **Flag 66 set:** this means a clue is found but not yet looked at. If
  any slot is shown, the flag is cleared (0x45ddff). A click on the
  highest-numbered slot shown is made ready (0x45dcf2). Once the line
  said on coming in ends, that click is passed to the board's click
  handler, so the new clue's line is said (0x45e690, 0x45e776). At the
  finale, nothing passes it on.

A click, taken by `SuspectsAndCluesNormalState` (0x45d2c0, its table at
0x45d4b0), starts the idle wait again (0x45d2e5). Then:

- **The jar** goes back to the place the board was opened from. From
  the boat trip, 27, it goes to the dig site, 31 (0x45d340).
- **A poster** says its suspect's line (0x45d456). At the finale, it
  deletes the player's save (0x43cdf0), puts the suspect's number in
  variable 8, and goes to place 6, the finale (0x45d38a to 0x45d453).
  Only the suspects met can be named, as only their posters are shown
  *(inferred)*.
- **A clue** says its line, at the finale too.

While the pointer is over a slot, its clue's text is shown on the
scroll (0x45e920, 0x45ebd0). Over a poster or the jar, only the button's
picture changes.

Every line is said on the board's one sound player at the Dialog
volume, variable 5 (0x4352f0). Each one cuts off the line before it
(0x41c9c0) *(inferred)*. A click's line leaves nothing to follow it
(0x435377), so a click while the first line is said means the new clue
isn't said *(inferred)*. Each 30 seconds without a click, the next idle
line is said, from the first, in turn (0x45d4c0, 0x45d509).

### The diary

The diary is `theDiaryScene`, a `DiaryScene` of one record:

- **At 0:** a number, 65535, which isn't read.
- **At 4:** its buttons (0x449e88).
- **At 8:** its book, `theDiaryAnimation`, an `AnimationInstance` of
  `TDdiary` at 0, 0 and depth 201 (0x449c6c).
- **At 12:** its pages, `theDiaryPages` (0x449fc5).

The pages are a `PageSetList` of five records. Each record's second
number is the mark of a spread's part in `TDdiary`: 3 to 7 (0x449d55).

Its two buttons:

- **Button 0:** no picture, cursor 154. It closes the diary and goes
  back to the place it was opened from, kept from variable 2 as it opens
  (0x449eb3, 0x449c29).
- **Button 1:** the pages' edge, picture 1989 at 538, 58, depth 301, with
  the paw. It turns to the next spread.

As it opens, the diary plays its first spread, mark 3 (0x449da0). Each
click on the edge plays the next. After the fifth comes the first again
(0x44a690), and there is no way back a page (0x449bc0). A click
part-way through a turn starts the next one at once (0x4064f0). The
spread's reading stops as the part does. The book's sounds are played
on its own channels (0x407290, 0x406570), which stopping a part stops
(0x423db0, 0x406b45) *(from the code)*.

Each spread's part has the same shape:

1. The sheet turns over, in seven frames of 83 ms.
2. The spread stays still.
3. A sound in `Mummy.MMA` is played, 1134 to 1138 for the five spreads,
   in which the diary's entry is read out.
4. The part waits on a held frame with cue 0, where the diary's cue
   callback stops it (0x449ccf, 0x423ee0).

The spreads are dated March 14th, 18th, 20th, 21st and 23rd in the
recording. The book's other parts, 1, 2, 8 to 14, are blank pages and a
turning corner that the diary never plays.

The game's code that goes to a place (0x402790) does something first
for places 11 and 38. It copies the screen as it stands, with each red,
green and blue value halved (0x43d020, 0.5), and the diary and the map
show that copy behind them (0x449f5a). So the place and its toolbar show
at half their brightness behind the book. In the recording, the
toolbar's colours under the diary are half those of the toolbar
uncovered, to within a few steps *(confirmed)*.

### The large map

`theMapScene` names five `Picture`s, 431 by 317 at 104, 81, and its
button. Variable 15 picks which map shows: 0 is 96 in `Mummy.MMP`
(`MapTrace_02`), 1 is 98, 2 is 95, 3 is 97 and 4 is 99 (0x44a33d,
0x44a508). Any other value shows none (0x44a34e). The map shows over
the place it was opened from at half its brightness, as the diary does.
Its one button is like the diary's button 0, and any click on it goes
back (0x44a1d0).

The map is opened at the dig site. There, a click on the map item in
the toolbar (item 10) runs sequence 42,
`theDigSiteSequenceViewLargeMap`, in place of holding it (0x44abe1).
The sequence sets flag 62 and goes to place 38. No other sequence goes
there.

## In Reluva

`readSuspectsAndClues()`, `readDiary()` and `readLargeMap()` read the
three screens from the scripts. `BoardPlayer`, `DiaryPlayer` and
`MapPlayer` play them, keeping the game's flags and variables in the
scene player they are opened from. On the viewer's Scenes page, the
toolbar's poster opens the board and its diary opens the diary. A
sequence that goes to place 38, as the dig site's
`theDigSiteSequenceViewLargeMap`, opens the map. Leaving a screen comes
back into the scene, as the game makes the place anew, coming in from
the screen's place. The board is opened with the place of the scene it
was opened from, so its jar from the boat trip goes to the dig site, 31.
A poster named at the finale deletes the save and goes to the finale,
6, which plays on through the credits, 7, and the brand, 51, to Sign
In.

The page takes the mouse button going down and up, as the game does: a
button pressed shows its held picture while the pointer stays on it,
and is clicked if it is let go there. Going off it lets go of it. A
press on what isn't a button, as the pulley puzzle's fish and the Sign
In scroll, is taken as it is pressed, as the page did all clicks
before *(guessed)*: their handlers weren't read for it. A button with no picture, as the
diary's button 0, covers the whole screen, behind everything, as the
place's picture does in the game. The book and the map take a click
and do nothing. Turning a page stops the reading. On the Scenes page,
Backspace is the game's Escape, as the viewer quits on Escape: it
closes the diary and the map. The place's music plays on behind them,
as in the game, since none of the three sets music of its own.

## Sources and checks

- **The code:** the board's constructor (0x45d520 to 0x45e52c), its
  state's click and timeout handlers (0x45d2c0, 0x45d4c0) and their
  helpers. The diary (0x449e70, 0x449bc0) and the map (0x44a1f0,
  0x44a1d0), and the stage's factory.
- **The data:** the screens' records in `Mummy.mms`, read with
  `mms-dump`, and `TDdiary` read with `mms-animation`.
- **Compared with a recording:** the board was drawn by the Scenes page
  with Starry and Joseph met. Next to a frame of the original with the
  same two met, the posters match. The page's diary at March 14th, next
  to the recording's at March 18th, has the book, its pages and its
  edge at the same points. The page's patch text was shown on the
  scroll with the pointer over its slot.
- **In the hosted game:** the diary opened from the toolbar, from a
  save at the dig site. A click on the pages' edge part-way through the
  March 14th reading turned at once to March 18th, as the code says.
  Escape, or a click at 15, 100 off the book, asked for the dig site
  (0x44a1a6, 0x43ca30), and it came back with a wipe and no book. On the
  fixed clock at 20,000 instructions a millisecond, the wipe began 4.8 s
  of the program's after the key or the click, the dig site being made
  again in the meantime with nothing drawn; at 80,000, 0.8 s.
- **Unit tests:** `scoobydoo.unit.scripts`, cases *board* and *diary
  and map*, on scripts built in the test.

## Open questions

None. A key pressed can't be seen in a recording, but the hosted game,
the original program, closed the diary on Escape.

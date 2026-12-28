# Scooby-Doo! Jinx at the Sphinx: the scripts

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scripts.cpp` · **Checked against:** the GSP CD's `Mummy.mms`, read with a script of our own, and the original running in `reluva-tool scoobydoo play` · **Confidence:** inferred from the data and from playing, unless marked

## Overview

The game's places, the people in them, what can be clicked, what is said
and what happens are data, not code: the 1,666 entries of `Mummy.mms`
([its layout](../formats/mms.md#the-table)). Each entry is
named and has a class, and an entry's records are its class's fields.
This page says what the records were found to mean: first from their
names and numbers, then by playing the game with what they said, which
worked at each step tried, from the rug game to the Sphinx's door
([running the game](running.md#the-third-and-fourth-clues-and-the-sphinxs-door)).

## How it works

### The application and its scenes

Entry 0, `theMummyApplication`, lists every scene, from
`theGameCenterScene` to `theBrandScene`, then the cursors, the common
data, the suspects and the clues. A place that changes as the story
goes on is more than one scene: the dock is
`theBoatDockNoPullyScene`, `theBoatDockPullyCompletedScene` and
`theBoatDockEmptyScene`, and the pyramid's corridor is one scene with
Daphne and one without.

Most places are a `GenericScene` that names a `CommonInteractionScene`.
Its records are pairs: a kind, and a number or an entry.

| Kind | What it is |
|---|---|
| 0 | Its background: a picture, as 42 in `Mummy.MMP` is `BKGD_Digsite.pict` |
| 1 | Its music: a sound in `Mummy.MMA`, as 1142 is `DigSite.aif` and 1144 `GameCenter.aif`, played looping as the scene is made (0x4356f2). The stage keeps the music last asked for: a scene with the same music lets it play on, and one with none stops it (0x436990, 0x43cb90) *(from the code)* |
| 2 | Its exits (`ExitMolecule`) |
| 3 | The gang and others in it (`AvatarInstance`), each at a point |
| 4, 5 | The sequences played on coming in and going out (`ExitSequenceSet`): a place and a sequence's number, as the dig site's `28` coming from the boat, 27, and `43` to `47` going back to it. Which plays is [picked by place](#coming-in-and-going-out) (0x435b75, 0x435d4d, 0x437bb0) *(from the code)* |
| 6 | The sequence played on the first visit ever, as the dig site's 27, `theDigSiteSequenceEnterFromBoatDeckFirstArrival`: played on entering while the save's [scenes seen](../formats/sav.md#the-scenes-seen) don't hold the scene (0x435e37, 0x437230, 0x430f50) *(from the code)*; 11 scenes have one |
| 7 | Its fright, as the town's `theTownCenterSequenceGhostScared`: on a click on what can be clicked (kind 8), a roll of 0 to 100 below the level's chance plays it in place of the click (0x436937, 0x43e6b0, 0x43e701); an exit never rolls (0x43e3f0). The chances are `theCommonApplicationData`'s 5, 10 and 20, for *Spooky*, *Spookier* and *Spooktacular* (0x43c830, 0x43cfe0) *(from the code)* |
| 8 | What can be clicked (`Clickable`), each with its animation and how many parts it plays in turn ([what a click is on](#what-a-click-is-on)) |
| 9 | The toolbar (`ToolbarScene`), as `theToolbarInfo` ([the toolbar](#the-toolbar)); the activity screens have none |
| 10 | Its pictures that come and go (`PictureObject`), each numbered and at a point |
| 11 | Its animating objects (`AnimationObject`): a number, a depth, an animation, played from its first frame, and [a cursor](#the-cursor), as the market's mummy, object 34, `GSmummy_TC`, unseen until a fright plays its part 20, and the camp's sparkle on the jade ushabti, 35 (0x4362a8, 0x436407) *(from the code)* |
| 12 | What the gang says when an item is dropped where it does nothing (`CharacterWithSound`), as `theGangInvalidInventoryResponse`: the next in turn from a random start, or, during an idle line, once it ends (0x436565, 0x437fd0, 0x43fc80) *(from the code)*; 25 scenes have it |
| 13 | None: the reader's table of kinds (0x436ce0) has no entry for it, and no scene has it *(from the code)* |
| 14, 16 | The idle lines the gang may say, and the scene's own (`CharacterWithSound`): who, one 32-bit number, and the sound and its file, as `theGangOutsideGenericTimeoutStatements` and `theSouvenirWithJosephTimeoutStatements` |
| 15, 17 | The idle sequences the gang may play, and the scene's own (`SequenceIDs`), by their numbers in the scene's sets, as `theGangInsideGenericTimeoutSequences` and `theSouvenirTimeoutSequences` |
| 18 | Numbers and sequences, in pairs: a picture object or animating object clicked that no rule takes plays one of the sequences paired with its number, at random (0x4366ee, 0x43ecb0, 0x437c40) *(from the code)*. The game looks the object up twice, once to see that it has any and once to pick, each drawing a number from the scene's draws (0x43ed7b, 0x43eda6) *(from the code)*. No scene has any |
| 19 | Its logic statements (`LogicStatementPool`), tried in turn, the first that holds played, on coming in, clicking and using an item ([logic statements](#logic-statements)) (0x436787, 0x437510) *(from the code)* |
| 20 | Its start-up logic (`LogicStatementPool`), as `theDigSiteStartupSequences`: tried on entering, and a sequence whose rule holds runs at once, as `theDigSiteSetupCharcoalSequence` (0x436861, 0x4373b9, 0x440120) *(from the code)*; 12 scenes have it |
| 21, 22 | The places it is entered from and left for the first time (`SceneAndGameState`), each with a flag ([saves](../formats/sav.md#the-flags)) (0x435c15, 0x435cb1, 0x437af0) *(from the code)* |
| 23 | Its sequences (`SequenceSet`), each with its number: one number for each sequence across the game, not its place in the set *(inferred)* |

The puzzles have classes of their own, such as `BoatPuzzleScene`,
`SuspectsAndCluesScene` and `MiniComputerGameScene`, with their levels
as data: the boat puzzle's counterweights and its fish, for each of its
three levels, each with three sets drawn from at random, are
`BoatPuzzleCounterweightList` and `BoatPuzzleFishCount` entries
([the classes](../formats/mms-classes.md)).

### Places

An exit's record is the place it leads to, then the rectangle that is
clicked, left, top, right and bottom, then its depth, the line said
of it in [help mode](#help-mode), or 65535 for none, and the cursor
shown over it (0x435701, 0x4316f0) *(from the code)*: the dig site's
way to the boat is 27, from 180, 363 to 640, 480, at depth 100, with
line 405 in `HD.MMA` and cursor 153. That the 100 is a depth, as the
other records' are, is *(inferred)*.
The places' numbers are those byte 123 of a save holds
([saves](running.md#the-way-to-the-stone)), which fits it holding the
place:

| Place | Where |
|---|---|
| 12 | The camp |
| 13 | The souvenir stall by the pyramid |
| 14 | The pyramid, outside |
| 15, 16 | The pyramid's entrance, and its corridor |
| 18, 20 | The servants' chamber, and the King's Chamber |
| 19 | The fruit stall |
| 21 | The market |
| 22, 23 | Joseph's rug tent, and its rug game |
| 24, 25, 26 | Papyrus Pizza, its bottle game, and its prize machine |
| 27, 28, 29 | The boat trip, the dock, and the pulley puzzle |
| 31 | The dig site |
| 33, 34 | The Sphinx's rear, and its front |
| 35, 36 | The Sphinx's inside, and its hidden chamber |
| 38 | The large map |

### Coming in and going out

On coming into a scene from a place (0x437230), the game plays, in
this order, the first it finds *(from the code)*:

1. Its first-arrival sequence (kind 6), if the save's
   [scenes seen](../formats/sav.md#the-scenes-seen) don't hold the
   scene yet; the entrance's first-time flags are then left as they are.
2. A sequence its logic statements (kind 19) pick.
3. Its entrance sequence from that place (kind 4).

Then it tries its start-up logic (kind 20) in any case.

Clicking an exit (0x43e3f0) plays a sequence the exit's logic
statements pick, after which the scene goes on as before: the sequence
hands back to the normal state (0x43e47b). Or else it plays the exit
sequence to its place (kind 5), handing on to the scene's
`EndSceneState` (0x43e4e6, made at 0x436af4), which holds the exit's
place and has the stage go there as it starts (0x43fc20, the stage's
slot 0x6c); with no exit sequence, it goes to that state at once
(0x43e55a) *(from the code)*. The exit sequences have no step 9: the
dig site's to the boat end in their lines and parts. It rolls for no fright:
that is a click on what can be clicked ([below](#what-a-click-is-on)).

An entrance or exit sequence is picked by place (0x437af0, 0x437bb0)
*(from the code)*:

- **A place with no first-time flag** (kinds 21 and 22) plays any of
  its sequences, at random.
- **The first time**, with its flag clear, it plays its first sequence
  and sets the flag. The flag is set even if the place has no sequence.
- **Later times** play any but the first, at random, or none if it has
  only one.

The dig site's way to the boat, 27, has flag 15: the first time the
gang goes, `theDigSiteSequenceExitToBoatDeckFirst` plays, and later one
of `theDigSiteSequenceExitToBoatDeckNoStone01` to `04`. Coming back from
the boat there is no flag and one sequence,
`theDigSiteSequenceEnterFromBoatDeckSubsequent`; on the first visit,
the first arrival plays in its place.

The game's draws include both ends (0x42b950): one from 0 to 100 for a
fright, so a chance of 5 is 5 in 101.

### What a click is on

Everything a scene shows is a visual, and an exit is an unseen box
(`MM2DBoxVisual`, 0x424f60) *(from the code)*. A click goes to the
frontmost visual the point is on, and to what that one does with a
click, or to nothing if it does nothing with one (0x424b10, 0x412a00,
0x412a40) *(from the code)*:

- **A box**, as an exit, is under the point inside it, the right and
  bottom edges outside (0x424e80).
- **A picture**, as the scene's pictures and the layers of its
  animations, is under the point inside its box where the pixel's
  transparency is at most a level the game sets to 254 at start
  (0x425040, 0x412e70, 0x43c87a): anywhere not wholly clear.

The characters, what can be clicked, the picture objects and the
animating objects each have something done with a click: an
`OnClickMouseInterpreter` (0x434240), made for the characters as the
scene reads them (0x42f2fd, from kind 3's reader at 0x435a39) and for
the rest (0x431b83) *(from the code)*. Which visual is in front goes by
depth, as for drawing. The visuals are tried front to back and the
first one hit takes the click (0x41049d) *(from the code)*; that an
exit is behind what is drawn at its own depth is *(inferred)*.

What can be clicked is not tried against the logic statements. A click
on it first rolls for the scene's fright (kind 7) at the level's chance
([coming in and going out](#coming-in-and-going-out)), and if that
plays, nothing else does (0x43e6b0, 0x43e701). Otherwise it plays its
next part (0x431cf0): if its animation has stopped, it plays the part
at mark 2 plus a count, and the count goes on by one, back to 0 at the
record's number of parts. A click while a part plays does nothing. It
starts on part 1, still; the dig site's tent has three parts, its three
fireworks *(from the code)*. Every clickable's animation has a part 1
*(inferred)*.

A character clicked with no rule that takes it (0x42fbf0) says a line
from their click lines, the `Dialog` their `AvatarInstance` names, each
a part to play and the line, in turn, or plays a fidget
([playing a scene](#playing-a-scene)) *(from the code)*:

- **Busy**, as in a sequence or saying a line: nothing.
- **Lines only:** the next line, unless one is being said.
- **Fidgets only:** a fidget.
- **Both:** a fidget while a line is said; else a coin's toss, a line
  on even.

Daphne's at the dig site are lines 121 and 122, in part 6 and 7.

### The cursor

The game's cursors are `theGameCursors`, a `CursorSet` of 61 `Cursor`s,
each named by a number from 100 to 160, which the game makes as it
starts (0x43d240) *(from the code)*. A `Cursor`'s one 20-byte record is:

| Offset | Size | What |
| --- | --- | --- |
| 0 | 4 | Its number, as things name it: 100 the arrow, 101 and 160 the help cursors, 138 to 149 the items', 150 the Scooby Snack, 151 to 158 the eight arrows of the exits (down and left, down and right, down, left, right, up and left, up and right, up), 159 the open paw *(from the code)* |
| 4 | 2, 2 | The point in its pictures that is the mouse's: the picture is drawn with it at the pointer (0x43e050, 0x425a56), as the down arrow's 11, 37 at its tip *(from the code)* |
| 8 | 4 | How long each of its pictures shows, in milliseconds, before the next, the last followed by the first (0x43e080, 0x445a30): 80 for those with four. Only a cursor numbered 151 or more animates; the rest are made still, of their first picture, whatever this says (0x43d2a9, 0x425600) *(from the code)* |
| 12 | 4 | Its pictures: a `RawPicture`, a picture and its file each, as the paw's four, 1489 to 1492 in `HD.MMA` |
| 16 | 2, 2 | A sound, or 65535 for none, given to an animating cursor as it is made (0x43d29c, 0x445cb0): played as the cursor comes up, at the Sound Effects volume, variable 6, and stopped as it goes (0x445d90, 0x445e80) *(from the code)*. Only 160, the help cursor over what has help, has one: 504 in `HD.MMA`, `ScrappyHelpWiggle.AIF` |

Beside them the game keeps four of Windows' own, numbered 0 to 3: the
arrow, the text bar, the hourglass, and none at all (0x4201f8,
0x42023e, 0x420285, 0x4202da) *(from the code)*. Asked for cursor 0 or 2, the game gives
the one its field +0x4ec names in their place (0x43cb60): 3, none, as
it starts (0x43c6e6), and 100 while one of its other screens, as the
diary, the map or the boat puzzle, is up (0x4460a9, 0x446183)
*(from the code)*.

Each visual that takes a click has an `OnClickMouseInterpreter`, which
holds the cursor its maker names (0x4341b0, 0x412a80) and, asked for
the cursor to show, goes by what the game is doing (0x434370), as each
of its states sets it on starting *(from the code)*:

| What the game does | State | Cursor shown over a visual |
| --- | --- | --- |
| Waits for a click | `NormalState`, and the other screens' (0x43e394, 0x43ca50) | Its own |
| Holds an item | `InventoryState` (0x43eea4, 0x43cb00) | The item's, 138 and the item's number, over every visual alike |
| Holds a [Scooby Snack](#scooby-snacks) | `ScoobySnackState` (0x43fa5f) | 150, the Scooby Snack, alike |
| Help | `HelpState` (0x43f0c1, 0x43cac0) | 160 over a visual whose maker says it has [help](#help-mode), else 101 |
| Plays a sequence, or waits for a menu's sound or the main menu button's | `SequencePlayState`, `WaitForMenuSoundToFinishState`, `WaitForSoundToFinishState` (0x43f021, 0x43fee4, 0x43fc50, 0x43cb30) | None |

A visual's own cursor is:

- **The background's**: 100, the arrow (0x43565c), so the arrow shows
  wherever nothing else is *(from the code)*.
- **An exit's**: its record's last (offset 18): the market's way back
  to the camp is 159, the paw, and its way to the souvenir stall 152, the
  arrow down and right *(from the code)*.
- **A picture object's**: its record's last (offset 18), and an
  **animating object's** its fourth (offset 10): 159, or 100, the arrow,
  for what is only to be looked at, as the market's mummy
  *(from the code)*.
- **What can be clicked** and **the characters**: 159, the paw
  (0x431b83, 0x42f2fd) *(from the code)*.

### Help mode

Clicking Scrappy on the toolbar, its button 1, puts the game in its
`HelpState` (0x43e820, 0x43ead9), which keeps the state it came from
*(from the code)*. The cursor is then 160 over what has help and 101
elsewhere ([the cursor](#the-cursor)): the characters, whether or not
they have a line (0x42f2fb), and the exits and picture objects that
have one (0x431735) *(from the code)*.

A click in it has Scrappy, the toolbar's character, say a line in his
talking part (mark 6), as the gang's idle lines are said
(0x43ffa0, 0x440000), and goes back to the state it came from
*(from the code)*:

- **A character**: their `Avatar`'s kind 7 record, a line and its file
  (0x43f2a0, 0x42eaf4), as Daphne's 464 in `HD.MMA`.
- **An exit**: its record's line, as the dig site's way to the boat's
  405 (0x43f120). The game does not check for an exit without one
  (one has 65535); Reluva says nothing for it.
- **A picture object**: its record's line, found by its number among
  the scene's picture objects (0x43f440, 0x437cd0). Seven have one:
  the dig site's flagstones, 23 to 27, line 431 in `HD.MMA`, the Sphinx
  rear's 15, line 426, and the hidden chamber's 19, line 442
  *(inferred)*.
- **Anything else**, as the background, what can be clicked, the
  animating objects and the toolbar: nothing said, and help mode ends
  without the clickable's part or fright (0x43e300, 0x43e310).

Nothing is said while an idle line, a wrong-item line or another help
line is being said (+0x138, 0x437d80); a click on an exit then does
nothing at all, and help mode stays, but on anything else help mode
ends all the same *(from the code)*.

The Escape key ends help mode too. The game makes Escape its command 5
([screens.md](screens.md#the-escape-key)), which a place's scene passes
to its state's slot 3 (0x437130). Help mode's goes back to the state it
came from (0x43e300); the normal state's does nothing (0x404410)
*(from the code)*. While the main menu button's sound plays, it goes
to the menu at once ([below](#the-main-menu-button)). On the viewer's
Scenes page, Backspace stands for
Escape, which the viewer keeps for itself.

### Scooby Snacks

Clicking the toolbar's Snack box, its button 2, with a Snack or more
(variable 0) puts the game in its `ScoobySnackState`, which keeps the
state it came from, and the cursor is the Snack, 150, over everything
(0x43e856, 0x4382e0, 0x43fa10) *(from the code)*. With none, Scrappy
says the next of `theScrappyNoScoobySnackSoundPool`'s lines, 478 and
479 in `HD.MMA`, in turn from the first and kept from scene to scene,
unless a line is being said (0x43e8c1, 0x43ff20); the pool is the one
`theCommonApplicationData`'s first number names (0x43c7f8)
*(from the code)*.

A click with the Snack held (0x43fa70) *(from the code)*:

- **On Scooby or Shaggy** (persons 1 and 4), unless they are busy, has
  them eat it, their part 199, takes one from variable 0 (0x438120,
  0x438260), and at the camp also sets flag 5 (0x44dec0). It then tries
  the scene's rules, the same as for a click, for the event "a Snack
  given" (what 4, target 3) and plays the first that holds; none of the
  game's rules tests for it. Then the game goes back to the state it
  came from.
- **At the pyramid's entrance and the Sphinx's rear** (places 15 and
  33), whose scenes the stage makes as `ScenePyramidEntrance` and
  `SceneSphinxRear` (0x4557a0, 0x45d1a0), a Snack given also takes one
  from the Snacks still needed there, variable 18 or 20, while it is
  above 0, and the toolbar slides only once that is 0 (0x4558c0,
  0x45d260, each scene's slot 18) *(from the code)*. Their toolbars'
  buttons are the normal state's (0x404020) *(from the code)*.
- **On a picture object, an animating object or what can be clicked**:
  nothing at all, and the Snack stays held (slot 14 is empty).
- **On anything else**, another character, an exit or the background:
  the gang say their wrong-item line, as for [an item](#using-an-item)
  (0x43f8c0), and the game goes back.

### The toolbar

Each scene's kind 9 names the toolbar, `theToolbarInfo`, whose records
are a kind and an entry, or for kind 7 two numbers. The points they
give are from the corner of kind 0's box, 0, 410, so the toolbar lies
along the bottom 70 rows of the screen, over the scene, with no picture
of its own behind it; the scene shows through between its buttons
*(confirmed)*:

| Kind | What it is |
|---|---|
| 0 | `toolbarInfo` (`ToolbarData`): its box, 0, 410 to 640, 480; then how far across it is moved to be down, -520, which the dump shows as a reference, `theTownCenterSequenceLeaveToGameCenter`, being entry 520; then its slide's milliseconds a step, 30, and pixels a step, 15 (0x444f81, 0x444fa6, 0x444fb5) *(from the code)* |
| 1 | The main menu's button (`Picture`): picture 1570 at 12, 0, depth 201 |
| 2 | The suspects and clues' button (`Picture`), the *Wanted* poster: 1591 at 215, 5 |
| 3 | The item slots (`InventorySlots`): an empty slot's picture, 1538, and a full one's, 1539; the four slots' points, 476, 430, 380 and 330 across, 5 down; the slots' depth, 201, and the items', 301 |
| 4 | The Mystery Machine (`AnimationInstance`): `TOOLBAR_MM` at 530, 8 |
| 5 | The Snack box (`AnimationInstance`): `TOOLBAR_SS` at 150, 2 |
| 6 | The count's digits (`RawPictureList`): a number, a picture and its file, and two numbers, 0 to 9 in turn; 0 is 1601, 1 to 9 are 1592 to 1600 |
| 7 | The count's point from the Snack box's, 35, 42 |
| 8 | Scrappy (`AvatarInstance`): `scrappyAvatar` at 90, 0, person 0, with `TOOLBAR_HELP` and mouths of his own |
| 9 | The diary (`PictureWithoutLayer`): 1525 at 280, 5 |
| 10 | Each item's picture (`InventoryData`): its number, then the picture, as `scarabLeftHalf`, item 0, 1529 |

What it shows *(from the code)*:

- **When it changes.** What the slots, the count and the diary show is
  set only when the toolbar is filled (0x401d20): as the scene is made,
  when an item is given or taken, and as a Snack held is given or put
  back (0x43fbc5, 0x43f956). In between, the count shows the Snacks as
  they were.
- **The slots.** The game keeps the items held as a list, each one
  given added at its end (0x430e60, 0x42b1a0), and the save keeps them
  in that order. The toolbar empties the four slots, then fills them
  from the list's head: the first item given is in the first slot, the
  rightmost (0x401d20). An empty slot shows 1538; a full one 1539, the
  fingerprint drawn bolder, with the item's picture over it (0x443e50).
- **The Snack count.** As the toolbar is filled, the Snack box plays its
  part 231, the box alone, and the count is drawn over it: two digits,
  the tens even when 0, side by side and centred on the count's point
  (0x442940). The digit 0 is drawn as a round purple eye, so with no
  Snacks the box looks back at the player. Its part 232 shakes the box
  with sound 506, and the digits are hidden while it plays (0x442910):
  as a Snack is taken out (0x43fa39), and at a sequence's step 10,
  which first brings the toolbar up if it is down (0x402270). At the
  shake's cue 0, its frame 21, the box goes back to part 231 and the
  digits show again, as they last were (0x44252f, 0x4428e0)
  *(from the code)*.
- **The diary**, once flag 4 is set, the first time the gang finds it
  (0x401e93, 0x444380).
- **The Mystery Machine** stands at its part 226 (0x444d53). Its part
  227 sounds the horn, 505, and goes on into 228, which loops the van
  driving; 229 is it braking. It pulls the toolbar, as below.
- **Scrappy** says help mode's lines and the no-Snack lines there,
  as the gang's speak theirs, his mouth moving
  ([Lips](#lips)) *(inferred)*.

A click on the toolbar is on one of its pictures, at a pixel not wholly
clear; elsewhere in its strip, it is the scene's, so the dig site's way
to the boat, along the bottom, can be clicked between the buttons
*(confirmed)*. The pointer over a button is the paw, 159 *(confirmed)*.
In the normal state its buttons are numbered (0x43e820, its table at
0x43ec04) *(from the code)*:

| Button | What it does |
|---|---|
| 0 | The main menu, the toolbar's record 1 (0x44447a): it plays `theCommonApplicationData`'s sound 961, `SignIn_ButtonQuit.AIF`, and the game goes to place 8, the main menu, once the sound ends ([below](#the-main-menu-button)) |
| 1 | Scrappy: [help mode](#help-mode) |
| 2 | The Snack box: [a Snack](#scooby-snacks) |
| 3 | The *Wanted* poster, record 2 (0x4444c6): the Suspects and Clues board, place 10 |
| 4 to 7 | Slots 0 to 3: the slot's item is held, and the game is in its `InventoryState` (0x43ee20) |
| 8 | The diary, record 9 (0x443f60, 0x4440e2): the diary, place 11 |
| 9 | The Mystery Machine (0x4452f0) |

Buttons 3 and 8 have no case in that table: the game's own normal state
takes them first (`MummyNormalState`, 0x404020), and sends the game to
place 10 or 11, which the stage makes as `SceneSuspectsAndClues` and
`SceneDiary` (0x40364a, 0x403690). It goes there as an exit's place is
gone to, keeping the place it came from (0x43ca30) *(from the code)*.
What those screens do is in [screens.md](screens.md).
In help mode, and with a
Snack or an item held, a click on the toolbar does nothing but go back
to the state the game came from (0x43e310, each state's slot 13)
*(from the code)*.

Drawn in Reluva over the dig site with the same items held, 0, 4 and
2, given in that order, flag 4 set, no Snacks and the toolbar up, the
strip matches a screenshot of the game's but for its pointer, and
Scooby's foot above the poster, his part a frame apart *(confirmed)*.

#### Up and down

The game makes a scene afresh each time the gang go there, and the old
one goes: the stage's slot 16 (0x4027c0) makes the scene the
application's number 0x184 names, and lets the last go (0x403d03)
*(from the code)*. Each scene makes its own toolbar, moved at once to
-520 across, down, where only the van shows, at the screen's left
(0x445171); then it is filled (0x401cd6). So every scene starts with
it down, as seen in the camp
([running.md](running.md#the-first-scene-and-a-game-saved-and-loaded))
*(confirmed)*. The toolbar is up when it is at 0 (0x445260).

The van starts a slide: unless one is already going, it plays its part
227 and starts the slide's thread (0x4452f0). Which way it goes is
taken from where the toolbar is as it starts. Each step moves it 15
pixels to the right, then the thread waits 30 ms (0x444bf0,
0x424110) *(from the code)*:

- **Down**, from 0: to the right, off the screen, until it would pass
  its right edge, 640. Then the van plays its part 229, and the toolbar
  is moved to -640, from where it comes on again from the left, until it
  would pass -520, where it stops with the van at part 226. It takes
  about 1.5 seconds.
- **Up**, from -520: to the right, the van playing 229 once 120 pixels
  or less are left, until it would pass 0, where it stops, the van at
  226. Then whatever was waiting for it to be up is done. It takes about
  a second.

The published walkthrough
([running.md](running.md#compared-with-a-recording)) bears this out
*(confirmed)*. Found frame by frame at its 25 frames a second, the van
moves 15 or 30 pixels a frame, about four steps of 15 to three frames.
All 26 slides up it shows take 26 or 27 frames, 1.04 to 1.08 seconds,
against 35 steps of 30 ms. The last step is short: the van stops at
530, so the toolbar at 0, once the recording's being about 1% wider
than twice the game is allowed for. Its eight clean slides down take
37 to 40 frames, 1.48 to 1.6 seconds, against 51 steps. A new scene
comes with the toolbar down even when it was up as the gang left the
last one.

What slides it *(from the code)*:

- **The van**, button 9, either way (0x43eb82).
- **An item given** (the scene's slot 14, 0x401ec0), a diary found
  (0x402140) and step 10 (0x402270): each does what it does at once if
  the toolbar is up, and if it is down brings it up and does it then
  (0x445270). If a slide is already going, the toolbar is not brought
  up and what was asked is not done: the slots then show the item only
  the next time it is filled.
- **A Snack given**: taking it sends the toolbar the other way, down
  since it was up for the Snack box (0x438260, 0x4382d2). At the
  pyramid's entrance and the Sphinx's rear, only with the last Snack
  needed there ([above](#scooby-snacks); 0x455916, 0x45d2b6).

Taking an item away fills the toolbar at once, wherever it is
(0x4020c0).

### The main menu button

The toolbar's main menu button plays `theCommonApplicationData`'s sound
961, `SignIn_ButtonQuit.AIF`, two seconds long, on the scene's own
channel, and puts the scene in its `WaitForSoundToFinishState`, holding
place 8, the main menu (0x43e9e6, 0x435140, 0x434c1a) *(from the code)*:

- **The cursor** is hidden as it starts (0x43fc50, 0x43cb30)
  *(from the code)*.
- **A click** does nothing: the state's table has no slots for one.
  In the game, the Wanted poster clicked half a second and a second
  after the button, and the gang after a second and a half, did
  nothing, and the menu came when it would have; the poster clicked
  alone opened the board within half a second *(confirmed)*.
- **When the sound ends**, its channel tells the state (0x41c4f0,
  0x40eaa0), which goes to place 8 (0x43fea0, 0x42e4f0)
  *(from the code)*.
- **Escape** goes there at once (0x43fe80) *(from the code)*.

Without the sound (-1) the game goes at once (0x43eacc)
*(from the code)*. In the game, clicked at 118.0 seconds, the main menu began
its wipe at 120.4, and with Escape at 118.5, at 118.7: the sound's two
seconds, then a fifth of a second to make the menu; the paw over the
button was gone from the click on *(confirmed)*.

### Using an item

With an item held, the game is in its `InventoryState` (0x478794). Using
it on an exit, a person or an object tries the scene's rules for an
item used on it (0x43f600, 0x43f700, 0x43f7e0), and if none holds, the
gang says the item does nothing (0x43f8c0) *(from the code)*; its other
handlers, as for a click on nothing, say so at once (0x43e300,
0x43e310), which fits their being for the other places a click can land
*(inferred)*.

What they say is the scene's next wrong-item line (kind 12), in turn
from one drawn as the scene is read (0x436598, 0x437fd0), by its
speaker in their talking part (mark 6), as an idle line is said, and
whether or not they are busy *(from the code)*. While an idle line or
another of these is said, it waits for that line to end
(`PlayInvalidInventoryOnDoneTalkingState`, 0x43fc80) *(from the code)*.
The dig site's first is Velma's line 5 in `HD.MMA` with the seed
`mms-scene-play` uses.

### Logic statements

A `LogicStatement` is the rule for one thing that can happen in a scene:
a list of pairs, a kind and a value, all but the last a condition, the
last what to play. The game tries them in turn (0x437550): a condition
that fails ends the rule with nothing to play *(from the code)*.

| Kind | Meaning |
|---|---|
| 0 | What happened: 0 a click, 1 an item used from the toolbar, 3 the scene entered, 4 a [Scooby Snack given](#scooby-snacks), 5 its start-up |
| 1 | The item used, when one is |
| 2 | The person clicked, or the item used on |
| 3 | The picture object or clickable clicked, or the item used on, by its number |
| 4 | The exit clicked, or the item used on, by the place it leads to |
| 5 | The place the gang came from, or the exit's: the same number in what happened |
| 6, 7 | An item the gang has, or hasn't (0x4376d2, 0x437729) |
| 8 | A comparison of the next two pairs, signed: 0 equal, 1 not equal, 2 less, 3 at most, 4 more, 5 at least (0x437780, 0x437a08); any other never holds |
| 9 | In a comparison, a variable's value (0x4377bd, 0x430e50) |
| 10 | A flag's, 0 or 1 (0x43780d, 0x430e40) |
| 11 | A number |
| 12 | A number, as 1 if it isn't 0, else 0: the 0 or 1 a flag is compared with (0x437879, 0x419ce0) *(from the code)* |
| 13 | 1 if the scene hasn't been seen, 0 if it has, its value not read (0x4378a1, 0x430f50) |
| 14 | The sequence to play, by its number in the scene's set |

What happened says what was clicked or used on (0 an exit, 1 a picture
object or clickable, 2 a person, 3 nothing), and the item, the person,
the object's number and the place *(from the code)*. Coming in, it is
"entered, from" the place the gang was (0x4372a0); the start-up rules
are tried with "start-up" (0x4373c3); clicking an exit is "a click, on
the exit to" its place (0x43e44a).

`theDigSiteOnClickOnCharcoal` is "a click, on picture object 7: play
sequence 29"; `theSphinxRearClickWithPoinsettaStone` is "an item used,
on the exit to place 35, the item 11: play sequence 274".

### Sequences

A `Sequence` is a list of steps, an operation and its numbers:

| Step | What it does |
|---|---|
| 0, 1 | Who speaks (the person's number, as an `Avatar`'s first record gives it), then the line they say: a sound and its file, 10000 for `HD.MMA`, else `Mummy.MMA` |
| 2, 3 | A person, then the part of their animation they play, by its mark: `2 1`, `3 19` is Scooby playing part 19 |
| 4 | A film, and its file, as the films' files number themselves at `0x18`: 3000 `Mummy.MMF`, 1000 `Mummy_01.MMF`, 2000 `Mummy_02.MMF`, 0 `Mummy_HD.MMF` |
| 5 | An `Animation` played over the whole screen, named as an entry: `Intro_01d`, `GStownCenter`; the steps after it wait for it to end |
| 6 | An animating object, by its number, and the step after it, a 3, the part it plays: `6 34`, `3 20` has the mummy appear and give chase (0x440740, 0x437d20, 0x4064c0) *(from the code)* |
| 13 | A picture object or an animating object, by its number, shown (0x4407fd, 0x437f30, 0x4117d0) *(from the code)* |
| 7, 8 | An item given, or taken away, through the scene's slots 14 and 15 (0x4407cf, 0x4407f5, 0x401ec0, 0x4020c0); one given brings [the toolbar](#up-and-down) up *(from the code)* |
| 9 | Going to a place |
| 10 | The toolbar brought up, and the Snack box shaken, its count hidden while it plays; its number always 0. It follows Snacks given or taken (0x44078d, the scene's 0x402270, 0x442910) *(from the code)* |
| 11 | The mystery's next clue given, its number always 0: every sequence that hands over a clue has it. It sets the first of flags 67 to 72, the board's clues found, that isn't set, unless all are, and flag 66, a clue not yet looked at (0x440799, 0x438230, 0x401a60) *(from the code)* |
| 12 | Flag 4 set the first time and the toolbar filled again, brought up first if it is down, its number always 0: only the servants' chamber's two diary sequences have it (0x4407a5, 0x402140) ([formats/sav.md](../formats/sav.md#the-flags)) *(from the code)* |
| 14 | The same, hidden: the charcoal picked up, the sparkle once the statue is had (0x440825) *(from the code)* |
| 15, 16 | The scene's music played again from its start, looping, or stopped: 16 comes before films and the gang's frights, and 15 after them (0x440d84, 0x440d94, 0x43cc30, 0x43cc50). The music stays the one kept, so a scene entered after a 16 with the same music stays silent until a 15 (0x43cb90) *(from the code)* |
| 17, 18 | A sequence, by its number in the scene's set, added to the scene's own idle sequences, or taken from them: the servants' chamber's 229 to 236, the dig site's 30 to 32 (0x44084c, 0x440872, 0x438320, 0x438420) *(from the code)*. No sequence has an 18 |
| 19 | The scene's own idle sequences emptied, its number always 0: the dig site's `...Add...Timeout` sequences have it before their 17s, so they replace them (0x440898, 0x438490) *(from the code)* |
| 28 | A picture object, named as an entry: the boat dock's hook and rope |
| 29, 30 | A variable set, and its value |
| 31, 32 | A flag set, and its value |
| 33 | Waiting for the lines and the parts asked before it to end |
| 34 | A wait, in milliseconds: 400 to 1300 |

Step 4 is a film because each number fits the film of that number in
that file: finding the stone at the dig site is `4 8 2000`,
`DSresolveCorrect.flm`, and missing it `4 9 2000` to `4 11 2000`, the
three `DSresolveIncorrect` films; the pizzeria's first visit is `4 5
3000` with the Turnbuckles there and `4 4 3000` without,
`PPfirstEntryWithTrnbuckles.flm` and `PPfirstEntryNoTrnbuckles.flm`
*(confirmed)*.

Picking up the charcoal, for one, is three lines, the charcoal's picture
hidden, item 2 given, and flag 3 set; finding the stone turns the
five flagstones' pictures over, takes the map (item 10) away and gives the stone
(item 11).

### Animations

An `Animation` entry is a run of 10-byte records, each a kind and four
numbers, then the animation's name. The game's people, the places'
backgrounds and the things that react to a click are each one: a
`Clickable` names its animation, as the dig site's tent names
`DSclickTent`. All 134 read as this table says, with no record left
over:

| Kind | Numbers | What it is |
|---|---|---|
| 0 | 0 | The first record, always 0 |
| 3 | 0 | The fourth record: not 0 would have the animation skip frames that are late by more than half their time (0x4067c0, 0x406cb0). 0 in every animation *(from the code)* |
| 1 | The number of layers | The second record: the layers it draws in, numbered from 0. No layer past it is used |
| 2 | 0 to 4 | The third record: how many sound channels the animation has (0x406627); every kind 8 names one below it *(from the code)* |
| 5 | A mark, and a time | A frame begins. The mark is 0, or a number for a part that starts here; the last frame's is 32767. The time is how long it shows, in milliseconds: 83 most often, a twelfth of a second. 65535 is a frame that waits |
| 6 | A layer, its number plus one or 65535, and a point | What the layer shows from this frame on: at the point, or nothing (65535) |
| 7 | A picture, and its file | The picture the layer before it shows now; without it, a layer keeps its picture and moves |
| 8 | A channel, and a stop rule | The channel the next sound plays on, stopped first: with 0, any sound waiting on it is dropped too (0x407254, 0x41c410) *(from the code)*; mostly `1 1` |
| 9 | A sound, and its file | A sound played at the frame |
| 10 | A cue, 0 to 5 | Told, as the frame shows, to whatever waits on the animation for that number (0x406ef1, 0x4072e0) *(from the code)*. 0 ends a part: the character stands again, and a sequence waiting on the part goes on, unless the character's line is still playing (0x4418a0, 0x4418b9). 2 lets a sequence go on while the part plays (0x441820). 1, only in Scooby's standing part, is where he may start a line or a part ([below](#running-a-sequence)). 1 to 5 are also in the prize machine's lights, where the scene takes them as where the light is ([the prize machine](#the-prize-machine-and-the-bottle-game)), and 5 in each of the rug game's rugs, where it lands on its pile (0x4587c0, 0x458a10) *(from the code)*; no other animation has 3 to 5 |
| 11 | A mark | The frame after this one is the first frame with that mark, not the next: a loop, or a jump. With no frame of that mark, the animation is at its end (0x406f62, 0x406c00) *(from the code)*. Mostly 1 to 8, and 178, 179, 180 and 228 in the prize machine's lights and coin and the toolbar's main menu |

Kinds 12 to 15 are read by the game but in no animation: 12 jumps to
a mark if a channel is silent, 13 keeps a frame from catching up when
late, and 14 and 15 do nothing (0x406fb0, 0x406f41, 0x4073e0)
*(from the code)*.

Pictures and sounds are named as in the rest of the script, by their
number and the file's: `DSclickTent`'s first picture is 67 in
`Mummy.MMP`, `DSclickTent_HS`, and its first sound 1165 in `Mummy.MMA`,
`DSclickFireworks01.aif`. The parts by mark fit what a click does: the
tent holds still on its first part, and its three other parts are the
fireworks the gang set off by clicking it, one each time (0x431cf0)
*(from the code)*.

Among the prize machine's animations are prizes named
`RGprizeScarab` and `RGprizeSSnacks`; the coins played there won the
scarab's other half ([the prize machine](#the-prize-machine-and-the-bottle-game)).

Kind 11 is read as a jump because all 196 of them name a mark in their
own animation, 78 of them the part they are in, and because the game
plays Scooby's standing part so: its frames show pictures 813 to 825,
and frame 21, at 824, has `11 2`. Thirty seconds of the dig site
captured from the game, ten frames a second, showed 813 to 824 over and
over, once a second, and never 825 *(confirmed)*.

The animation's thread runs a frame's records, by a switch on their
kind (0x406da0, its table at 0x4070cc), up to the next frame's kind 5
(0x406cb0), then waits the frame's time; a time of 0 or below, as 65535
is, waits for good: no timer moves it, and only another part asked
for starts the thread again, as a character's next line, part or
fidget (0x407100, 0x4064f0) *(from the code)*. Kind 11 goes on to its mark as
a part does when it starts (0x406c00): it looks from the first record
for a kind 5 with that mark and goes there, so the frame jumped to is
the next one shown *(from the code)*.

### Drawing a scene

A scene's still, before anything moves, is drawn from its records
*(confirmed: the dig site drawn so matched the game's own frame, with
every one of the gang where the game put them)*:

- **The background** is kind 0's picture, drawn first.
- **Its pictures that come and go** (kind 10, `PictureObject`): each
  record is a number, a picture, a depth, the picture's top left corner,
  the line said of it in [help mode](#help-mode) or 65535 for none
  (0x4360b1), and a cursor. The dig site's charcoal is number 7,
  `INVcharcoal.PICT` at 581, 335, with no line; seven have one.
- **What can be clicked** (kind 8, `Clickable`): a number, a depth, a
  number not known (3 at the dig site), and an animation, drawn as its
  first part first shows: the tent's top, at 393, 164.
- **The characters** (kind 3, `AvatarInstance`): a character (an
  `Avatar`), a point, a depth and a dialog. The character's kind 1
  record names their animation, whose layers' points are from the
  character's point. Its part at mark 2 has them standing: Fred's body,
  `FredA_Idle_ZERO`, at 0, 0, as the first frame that shows anything
  in it. Mark 1 is their lips alone.
- **By depth**, the deeper in front: Scooby, at 601, stands over Velma,
  at 401, as in the game. Pictures and clickables are mostly 201, the
  gang 301 to 701 (Daphne, Velma, Fred, Scooby, Shaggy at the dig site),
  and the pizzeria's table and its napkin 801 to 1101.

What a still leaves out: the toolbar (kind 9), which the game draws over
it, and whether a picture is showing: every picture that comes and goes
is drawn, though a logic statement may hide it, as the Sphinx's open
door is drawn before it opens. The boat trip names no background, and
the puzzles' scenes, such as `RugBoothGameScene`, name no
`CommonInteractionScene`, so neither is drawn this way.

### Playing a scene

A scene plays as its still is drawn, each animation from its part, a
frame at a time for the frame's time:

- **A part** runs from the frame with its mark, or the first frame for
  mark 0, and ends at the next part's first frame, or the last frame.
  Its layers stay as its last frame left them, often emptied.
- **A jump** (kind 11) goes to the frame with its mark when the frame
  with it has had its time.
- **A frame that waits** (65535) stays until the game moves it on. Fred,
  Daphne, Velma and Shaggy stand on one in their standing part.
  Scooby's standing part loops instead.
- **What can be clicked** plays its first part, the part at frame 0, and
  stays at its end: the tent holds still *(inferred)*.
- **The characters stand**, and stand again when a part they play ends.

Every animation of the gang has the same parts 1 to 8:

| Mark | What it is |
|---|---|
| 1 | Their mouths alone, one after another ([Lips](#lips)) |
| 2 | Standing |
| 3, 4, 5 | Fidgets that end on their own, on cue 0 *(from the code)* |
| 6, 7, 8 | Talking: standing, with their mouth in layer 8 ([Lips](#lips)); each loops back to its own mark. A line plays part 6 ([below](#running-a-sequence)) |

Now and then one of the gang fidgets while the rest stand: in the thirty
seconds captured at the dig site, Fred played parts 3 and 4 (matched by
their pictures), and Scooby and Daphne one each, about five seconds
apart, one at a time; Velma and Shaggy didn't *(confirmed)*. A
recording of the original at the same place showed the same beat: one
at a time, 5 seconds apart, all five of the gang in turn, and none while
a line played ([running the game](running.md#compared-with-a-recording))
*(confirmed)*.

The game's idle timer does it *(from the code)*:

- **It ticks every 5 seconds** (0x42fb4d), and only while the scene
  waits for the player. When no sequence is running it starts again
  from nothing, so the first tick is 5 seconds after a sequence ends
  (0x43e3b6, 0x42fe50).
- **Four ticks fidget** (0x42ff46). Each picks one of the scene's
  characters at random, whoever it is (0x42ff50). One that is busy, or
  has none of parts 3 to 5, lets the tick go by (0x42ff6e, 0x42ef70).
- **Each character has their own turn of fidgets:** 3, then 4, then 5,
  and back to 3, skipping a part their animation doesn't have
  (0x42f190, starting from 3 at 0x42edf8).
- **The fifth tick is an idle line or sequence,** and the count starts
  again (0x43024a). The first in a scene is the first of its own idle
  lines. After that a coin is tossed: a line, picked at random from the
  scene's and the gang's, or a sequence, picked the same way from
  theirs (0x430042). A line whose speaker is busy is let go, and still
  counts (0x4300a9).
- **Busy is the character's own say** (vtable slot 3) *(from the
  code)*:
  - Scooby is busy while a line or part waits in his queue for his cue
    (0x42fb30). It is set as one is queued (0x42f682, 0x42f6f2) and
    cleared at each ready cue (0x42f8ff), so he isn't busy while he
    talks or fidgets. A fidget picked then waits for the cue, which
    only his standing part has.
  - The others are busy while their animation's thread runs (0x42ef60,
    0x406550). The thread stops, with its flag set (0x423e2d,
    0x423f8f), on a frame whose time is 0 or less, read as a signed
    word (0x419d4d, 0x407108), so 65535; or at the animation's end
    (0x406ad2, 0x424186). So Fred, Daphne, Velma and Shaggy are free
    once their standing part comes to its last frame, which waits, and
    busy while they talk or fidget. No frame of any animation has a
    time of 0.

Which list is which is read from their names and the order the timer
keeps them in (kinds 14 and 15 first, then 16 and 17) *(inferred)*; a
scene's first idle line being its own fits it: at the souvenir stall it
is line 453, the stall's one line. Reluva plays them so. The dig site
left alone has the gang's lines at 50, 75 and 125 seconds; it has no
idle sequences, so a toss for one passes with nothing. The stall says
its own line at 25 seconds, then plays `theSouvenirTimeoutSequenceFirst`
at 50. An idle sequence stops the timer until it ends *(inferred)*.

The original, left alone at the stall for two minutes, kept that beat
*(confirmed)*. Timed from the end of the film the gang arrive with
(28.47 seconds into the recording), the ticks fall every 5 seconds:

- **Idle lines on ticks 5, 10 and 15:** line 453, the stall's own, at
  53.81 seconds; Scooby's line 156 of the gang's at 78.55; Daphne's
  119 at 103.49. The timer went on through each line, as Reluva has it.
- **Scooby starts his late, at his cue:** 0.34 and 0.08 seconds after
  the tick, where Daphne's started on it.
- **One character fidgets twice, in turn:** Velma's rub of her glasses,
  part 3, whose sound comes 0.83 seconds in, at 59.32 (tick 6); then
  part 4, whose sound comes 5.83 seconds in, at 129.31 (tick 19).
  Scooby's sniff came on ticks 1, 3 and 12, and Shaggy's snack on
  tick 21.
- **Tick 20 played nothing heard:** no line, and none of the first
  lines of the gang's or the stall's idle sequences. Velma was still in
  her part 4 then, so it fits her line being picked and let go as she
  was busy *(inferred)*.

Every `Avatar` of the gang has the same records 2 to 5 (`2 2`, `3 8`,
`4 80`, `5 1`) *(from the code)*:

- **Record 2** is the part the character stands in, mark 2. They start
  in it, and go back to it when a part ends on cue 0 (0x42ea54, 0x4414ed,
  0x441559, 0x4418a0).
- **Records 3 and 4** are for their lips ([Lips](#lips)).
- **Record 5** goes to the animation that draws the mouth, which makes
  one more thread than its number (0x42eac7, 0x441340, 0x44137d). What
  the threads do isn't known.

### Running a sequence

A sequence is run a step at a time, as the table above reads it, until
a step waits:

Each line and part the sequence asks for is counted, and handed to the
character with a call back that takes one off the count (0x44053f,
0x4405cc, 0x440320). A character keeps one such call back: what is asked
of them next takes its place, and calls the one before
(0x4416e9, 0x441a3c) *(from the code)*.

- **A line** takes as long as its sound plays: the sounds' table gives
  each sound's length ([the sounds' table](../formats/mma.md#the-table)).
  The speaker plays part 6 while it does, whoever they are and whatever
  they were playing: the step asks for that mark, through the same
  call as a part (0x440575, 0x42eee0, 0x4064f0, 0x441728). Their mouth
  moves with it ([Lips](#lips)). When the sound ends the speaker plays
  their standing part again, even a part asked of them since the line
  began, and the sequence is told (0x441930, 0x441b00) *(from the
  code)*. Each character plays their lines through a sound of their
  own, made for the line, and a new line ends only the speaker's last
  one (0x441b90, 0x441794) *(from the code)*: another's goes on under it.
  The credits rely on it. Ishmael's line 1161 takes 5.3 s and is
  followed only by a 2 s pause, so Scooby's line 82 is said over it, and
  the wait after Scooby's lasts until Ishmael's ends.
- **A part** (2, 3) is started, and the steps go on while it plays. It
  is done with at its cue 0, where the character stands again, or at
  its cue 2, where it plays on (0x4418a0, 0x441820) *(from the code)*.
  Every part a sequence asks for has one or the other, in every
  animation of the person it is asked of *(from the code)*: nothing in
  the game ends a part at a frame that waits.
- **Scooby waits for his cue.** The game makes him a character of his
  own, the only one (person 1, 0x4359be). A line or a part asked of
  him is kept, and started only when his animation comes to cue 1
  (0x42f620, 0x42f690, 0x42f810). His standing part has it twice, every
  six frames, so he starts at most half a second late, and from the same
  pose each time. A part he is playing without that cue makes him wait
  until he stands again. Parts 26 to 29, 32, 33, 65 to 67, 72 to 75,
  234, 236, 238 and 240 start at once (0x42f6ef). He keeps one request,
  so a second before the first starts takes its place; no sequence
  asks for two so close *(from the code)*. None of his parts waits on
  a frame, and the parts that loop without a cue, 6 to 8, end with a
  line, so he always comes back to standing *(from the code)*.
- **Waiting** (33) is for the count to come to 0: every line and part
  asked before it done with (0x440612, 0x440320) *(from the code)*.
- **A film** (4) plays over the whole screen, in place of the scene,
  and the steps after it wait until it ends (0x440f3b, cleared at
  0x440370) *(from the code)*. Its sound is the film's own
  ([the films' sound](../formats/mmf.md#the-sound)).
- **A whole-screen animation** (5) is drawn over everything, its layers
  at their own points, and goes when it ends. The steps after it wait
  for that too (0x4406f7, cleared at 0x440400) *(from the code)*.
- **A sequence ends** when its last step is run and nothing it waits on
  is left: a film, an animation or a wait in time. Lines and parts still
  playing don't hold it unless a step 33 waits for them (0x440db5).
- **The gang don't fidget** while a sequence runs, as a recording of the
  original showed through its lines and sequences *(confirmed)*.

So the dig site's first arrival from the boat has Fred turn (part 27),
then Daphne, Velma, Shaggy and Fred speak in turn, and the town's fright
has the mummy appear (object 34, part 20) and the gang jump (part 244
each), then the chase over the whole screen
(`GStownCenter`), then the market, place 12.

The speakers' numbers are the gang's: 1 Scooby, 2 Fred, 3 Daphne,
4 Shaggy, 5 Velma, as the lines' sounds' names end in each one's
initials (`22_14_01_1_sh.aif` said by person 4) *(inferred)*.

On the viewer's Scenes page, going to a place (step 9) opens it, as
[In Reluva](#in-reluva) says. The other steps are played, the items,
flags and variables kept, the clues given and the music played and
stopped ([In Reluva](#in-reluva)).

### Lips

A line's sound has its lips: a value for each 40 milliseconds of it, 0
in its silences ([the sounds' entries](../formats/mma.md#the-entries)).
While it plays, the speaker's mouth follows them *(from the code)*:

- **The mouths** are the `Avatar`'s kind 6 records, each naming a
  `LipsPicture`: a picture, its file, and a value given twice, in both
  bytes of a 16-bit field. Fred's are pictures 480, 481, 484, 485, 483
  and 482 of `HD.MMP`, with values 1, 3, 6, 8, 9 and 10; they go from
  shut to open wide, by their pictures.
- **Where:** the kind 3 record, 8 for all the gang, is the layer of
  their animation the mouth is drawn in: the game takes it as a layer's
  number (`0x406200`) and sets that layer's picture to the mouth
  (`0x441cdb`). The mouth goes where the part playing puts that layer.
  Parts 6, 7 and 8 put it on the face, Fred's at 22, 0 and Daphne's at
  17, 0, with their bodies as they stand; standing doesn't show it.
- **When:** the kind 4 record, 80, is how often the mouth may change, in
  milliseconds: the game runs its tick (`0x441c70`) again that long
  after each one (`0x424110`).
- **Which mouth:** at each tick the game takes the line's value at the
  sound's position, in milliseconds, over 40 (`0x4116d0`; 0 past the
  end). The mouth for it is the first whose value is above it, or the
  last if none is. The mouth shown moves at most one towards it each
  tick, so it opens and shuts a mouth at a time. A line starts from the
  first mouth: the tick sets it back when its state is 1 (`0x441c86`),
  as at a line's start *(inferred)*.

A run of the game showed it: with Fred speaking at the dig site, the
tick read thresholds 1, 3, 6, 8, 9, 10 and Fred's six pictures, every
80 ms, and his mouth was drawn at 384, 200, his point (362, 200) plus
22, 0. Daphne's was at 440, 200, her point plus 17, 0, matched in the
game's frames against her mouths' pictures *(confirmed)*.

A speaker plays part 6 while the line plays, and stands again when it
ends ([running a sequence](#running-a-sequence)); the mouth, in part
6's layer, goes with it *(from the code)*. No step asks for parts 7
and 8, but a click line can ask for 7 ([what a click is on](#what-a-click-is-on)).

### Items, flags and variables

The items (`InventoryData`) are numbered from 0: half a scarab, the
whole scarab, the charcoal, the coin, the flashlight, the papyrus (the
napkin), the charcoal and papyrus together, the statue, two
sarcophagus pictures, the map and the Poinsettia Stone.

Giving an item puts some together (0x401ec0) *(from the code)*: an
item held already is not given again; the whole scarab, 1, given with
the half held, 0, takes its place; and the charcoal, 2, and the papyrus,
5, either given with the other held, become item 6.

The flags and variables are the save's, numbered the same
([formats/sav.md](../formats/sav.md#the-flags), which lists all those
known). These were read from where they are set and tested:

- **Flag 3:** the charcoal has been picked up.
- **Flag 62:** the large map has been looked at.
- **Flag 63:** the Sphinx's door is open; **flag 71:** the fifth
  clue has been found, which going into the Sphinx needs.
- **Flag 88:** the napkin has been taken.
- **Variable 20:** the Scooby Snacks still needed to go into the
  Sphinx: 2, 3 or 4 by the level.
- **Flag 84:** the prize machine's scarab has been won; going back into
  the pizzeria then gives item 1, the whole scarab.
- **Variables 7 and 8:** at the finale, the one who did it and the
  suspect named, numbered as the clues number them (below). Variable 7
  is the culprit: `Scooby.ini`'s `Culprit` sets it
  ([formats/sav.md](../formats/sav.md#the-variables)). Variable 8 is 5
  in a new game, no one, and is the one named *(guessed)*.

### Clues and the finale

The 29 clues are `ClueInformation` entries, from `alienKeyChainClue` to
`wetBandagesClue`, listed in `theClues`. Each one's first number is its
own, from 0 to 28, and its second the suspect it points to: 0 Helmut,
1 Starry, 2 Ishmael, 3 Joseph, 4 the Turnbuckles, and 5 for
`finalTreasureClue` alone. Then come its picture on the board, three times, in `Mummy.MMP`
(`SCssAlienKeyChain` for the first), its text, and last the levels it
may be given at (below).
That the second number is the suspect was inferred from the clues three
games gave, with three culprits, which matched it. In the first, the patch (`nasaPatchClue`), the UFO
model (`flyingSaucerClue`), the star chart and the bumper sticker all
point to Starry, and the luggage tag to the Turnbuckles. Named at the
finale, Starry was the one who did it *(confirmed)*. Each suspect has
five or six clues, more than a game gives. A game picks the culprit at
random and keeps it in variable 7, and its five clues in variables 9 to
13: in three games at *Spooky*, four pointed to the culprit and one to
another suspect ([formats/sav.md](../formats/sav.md#the-variables)). In
the game played at *Spookier*, three pointed to Joseph, the culprit (the
paintbrush, the register tape and the snow globe), one to Starry (the
NASA patch) and one to the Turnbuckles (the hat feather); named at the
finale, Joseph was the one *(confirmed)*. At *Spooktacular*, three
pointed to the Turnbuckles, the culprit (the luggage tag, the T-shirt
and the torn tag), one to Ishmael (the fish hook) and one to Helmut (the
Egyptian figure, `egyptArtifactClue`); named at the finale, the
Turnbuckles were the ones *(confirmed)*.

The code that sets up the mystery chooses them so (0x401557 to
0x40183e) *(from the code)*:

- **The clues are sorted by their suspect:** the culprit's, the other
  suspects', and the treasure's, the one for suspect 5.
- **A clue's last number keeps it to a level:** 0 any level, 1 only
  *Spooky* and 2 only above it, against variable 3 (0x4015f1). Four
  clues have one: the archaeologist's brush (Helmut, 1), the invitation
  (Helmut, 2), the sextant (Ishmael, 2) and the photo (the Turnbuckles,
  1). So each culprit has four to six to draw from.
- **One of the five places, or two, goes to another suspect:** one at
  *Spooky*, two at *Spookier* and *Spooktacular*, the places drawn at
  random (0x40171e, 0x401700). The others get the culprit's clues. Each
  kind is drawn from a shuffled bag, so none comes twice (0x42ba60,
  0x42bab0, 0x401738).
- **Variables 9 to 13 get the five in that order,** and variable 14
  the treasure's clue, 8 (0x4017a8 to 0x401814).

The same code sets the rest of a new mystery: the flagstones the level
takes away and the one marked
([sav.md](../formats/sav.md#the-marked-flagstone)), the culprit, 5 in
variable 8 for no suspect named, and the Snacks the pyramid and the
Sphinx take, 2, 3 or 4 by the level (0x4013e0 to 0x40185e). Reluva's
`setUpMystery()` (`src/engines/scoobydoo/game/progress.cpp`) does it
as the level screen is clicked, its draws its own: at *Spookier* the
viewer gave the Turnbuckles three clues, and Joseph and Ishmael one
each.

Named on the board, a suspect's poster goes to place 6, the finale,
`theFinaleScene` ([screens.md](screens.md#the-suspects-and-clues-board)).
Its start-up logic picks the sequence for the suspect named and whether
they were the one, as `theFinaleSequenceHelmutYes`: the unmasking's
films, then step 9 to place 7. The credits there, `theCreditsScene`, a
`CreditsScene` the shared maker builds as the places are (0x43aad0),
play `theCreditsSequenceFirstArrival`, 206 steps of the gang and Ishmael
naming the makers, then go to place 51; the exit over the whole screen
goes there too. `theBrandScene` there plays Fred's line 81 and goes to
5, Sign In *(from the code)*. In the viewer,
naming Joseph at *Spookier* played the unmasking, the credits for
about three minutes, the brand and Sign In, with the save gone.

### The prize machine and the bottle game

`theRedemptionGameScene` names its five prizes (`RedemptionGamePrize`),
each a kind, the picture shown in its window (in `Mummy.MMP`), a point
and the animation played as it is won
([activities.md](activities.md#the-prize-machine)):

| Prize | Kind | Picture | Point | Animation |
|---|---|---|---|---|
| `rgScoobySnacks` | 0 | 1190, `RGprizeSnack` | 250, 206 | `RGprizeSSnacks` |
| `rgCheeseburger` | 1 | 1186, `RGprizeBurger` | 368, 118 | `RGprizeBurger` |
| `rgSandStatue` | 2 | 1192, `RGprizeStatue` | 368, 206 | `RGprizeSarcophagus` |
| `rgSandburger` | 2 | 1188, `RGprizeSandBurger` | 368, 206 | `RGprizeSandBurger` |
| `rgScarab` | 3 | 1189, `RGprizeScarab` | 250, 118 | `RGprizeScarab` |

The pictures are those the windows showed *(confirmed)*. Two more,
`RGprizeCoins` and `RGprizeSouvenir`, are in the file beside them, and
no prize names them *(from the code)*.

The scarab's point is the board's top left, where the light stopped
when it was won *(confirmed)*. Of the two of kind 2, the machine
shows one, chosen by a random number each time it is set up (0x4565dd)
*(from the code)*: a recording at *Spookier* showed the sand statue
there on two visits and the sandburger on a later one, in one game
*(confirmed)*. A prize won is shown no more: each has a flag, 80 to 83
([formats/sav.md](../formats/sav.md#the-prizes)) *(from the code)*. Its lights run
by one of three animations, `RGlightsSpooky`, `RGlightsSpookier` and
`RGlightsSpooktacular`, one for each level *(inferred)*. Each has a
part going round clockwise from the top left (mark 179) and one going
back the other way (mark 180), 125, 83 and 71 ms a bulb: the light was
seen going each way at *Spookier* *(confirmed)*. As the light comes to
a corner, its cue tells the scene which: 1 the top left, 2 the top
right, 3 the bottom right and 4 the bottom left; 5, on the bulb after
each corner, is between them. Each sets the machine's prize to its cue
less one (0x456a1c, 0x4299e0), and *Stop* gives the prize in the
window at the corner the light is on, and none between (0x457af0,
0x457c90) *(from the code)*.

`thePizzeriaFountainScene` names its levels (`pfLevels`), each a set of
six bottles, a tune and the whole tune's sound:

| Level | Bottles' notes | Tune | Sound |
|---|---|---|---|
| 1 | `Note1` to `Note6` | 0, 1, 2, 1, 0 | `BottleSong1.AIF` |
| 2 | `Note1` to `Note6` | 0, 1, 2, 4, 1, 2, 0 | `BottleSong2.AIF` |
| 3 | `Note3` to `Note8` | 5, 4, 3, 2, 1, 2, 3, 1, 4 | `BottleSong3.AIF` |

The bottles are numbered from the left, and each names its animation
(`PSFbottle01` to `06`); in theirs, mark 2 is a bottle under the
pointer and mark 137 a bottle struck *(inferred)*. The first tune was
played and won *(confirmed)*.

## In Reluva

`src/engines/scoobydoo/formats/scripts.cpp` (`ScriptFile`) reads the
classes and entries, and gives an entry's records as bytes and the entry
a reference names. `reluva-tool scoobydoo mms-dump <file> [entry...]`
prints entries as this page reads them, such as
`theDigSiteOnClickOnCharcoal`:

```text
#1242 theDigSiteOnClickOnCharcoal [LogicStatement] x3
    0 0 0 0 0
    3 7 0 0 0
    14 29 0 0 0
```

`ScriptFile::readAnimation` reads an animation as frames, each with its
layers' changes, pictures, sounds and other events, and
`reluva-tool scoobydoo mms-animation <file> <entry>...` prints them.

`src/engines/scoobydoo/formats/scenes.cpp` (`readSceneStill`) reads a
scene's still as [above](#drawing-a-scene), and
`reluva-tool scoobydoo mms-scene <game folder> <scene> <file.png>`
draws it, with the pictures from `HD.MMP` and the CD's `Mummy.MMP`, and
lists what it drew:

```text
theDigSiteScene: background 42 in file 0
  depth 201 at 393,164: picture 67 in file 0 (DSclickTent)
  depth 201 at 581,335: picture 1504 in file 10000 (theDigSitePictureObjects 7)
  depth 301 at 423,200: picture 229 in file 10000 (daphneAAvatar)
  depth 501 at 362,200: picture 479 in file 10000 (fredAAvatar)
```

`src/engines/scoobydoo/game/animation_player.cpp` (`AnimationPlayer`)
plays an animation's part, and `scene_player.cpp` (`ScenePlayer`) a
scene and a sequence in it, as [above](#playing-a-scene).
`reluva-tool scoobydoo mms-scene-play <game folder> <scene> <folder> [seconds] [frames a second] [sequence | arrival | from-<place> | to-<place> | click-<what>-<n> | use-<item>-<what>-<n> | at-<x>-<y> | use-<item>-at-<x>-<y> | help-at-<x>-<y> | snack-at-<x>-<y>] [flag-<n> | item-<n> | variable-<n>-<value>...]`
draws it as PNG frames, five seconds at twelve a second unless asked,
draws the speakers' mouths moving with their lines and the films in
place of the scene, writes the sequence's lines and films' sound,
decoded, into `sound.wav` from the times they start, as long as the
frames, and lists what the sequence did that isn't drawn:

```text
0.0 s: runs theDigSiteSequencePickUpCharcoal
0.0 s: person 4 says line 330 in file 0
1.6 s: person 5 says line 331 in file 0
2.7 s: person 2 says line 332 in file 0
5.8 s: gives item 2
5.8 s: flag 3 = 1
```

In place of a sequence, `arrival` plays the scene's first arrival
(kind 6), as on a first visit; `from-27` comes in from place 27, and
`to-27` takes an exit to it. The player keeps the game's
flags from one scene to the next, as its sequences and first visits set
them, so the first time it goes out to a place plays that place's first
sequence and later times the others. On the viewer's Scenes page, A
plays the first arrival, E the entrance from each of the scene's places
in turn, X the exit to each, and F the fright; X only plays the exit's
sequence, and stays.

The viewer's Scenes page plays the scene's music, looping, from when
it opens, and lets it play on into a scene with the same music, through
the lines, the films and the screens, as the game does; steps 15 and 16
play it again and stop it, and step 11 sets the next clue's flags.
`mms-scene-play` writes only the lines and films into `sound.wav`, not
the music.

An exit taken, by a click or `to-27`, goes to its place once its
sequence ends, as does a sequence's step 9, and the viewer's Scenes
page then opens the scene the game would make for the place
(`src/engines/scoobydoo/game/places.cpp`, from `MummyApplication`'s
references, [the classes](../formats/mms-classes.md#mummyapplication-204-bytes-1-entry)),
chosen as the game chooses by the flags, items and variables kept, and
comes into it from the place left: its first arrival the first time the
page goes there, as the save's scenes seen are kept by place
([saves](../formats/sav.md#the-scenes-seen)). Leaving the board, the
diary or the map for a place goes there too, and the page opens the
puzzles ([activities.md](activities.md)) and the menus
([menus.md](menus.md)) as screens. At place 50, where the program
ends, the page stops, as the game would, until R opens the scene again.
Clicking the camp's way to the town plays Fred's line 393, then
the town's first arrival, its film.

The player also tries the scene's logic statements, as the game does,
coming in, at start-up and on taking an exit, and keeps the items the
sequences give and take and the variables they set, with the flags,
from one scene to the next. `click-object-7`, `click-person-4` and
`click-exit-27` click, and `use-11-exit-35` uses item 11 on an exit,
playing what the rules pick, or for a picture or animating object no
rule takes, one of its kind 18 sequences, drawn as the game draws it; after the sequence, `flag-3`, `item-11`
and `variable-3-1` set the game's state first. At the Sphinx's rear,
`use-11-exit-35` plays `theSphinxRearSequenceHieroglyphClickWithPoinsetta`;
at the dig site with `item-11`, `to-27` plays
`theDigSiteSequenceExitToBoatDeckWithStone` in place of its exit
sequences.

`at-590-345` clicks at a point, on what is there as
[above](#what-a-click-is-on), and `use-11-at-300-470` uses item 11
there. An exit clicked is taken; what can be clicked rolls for the
fright at variable 3's level, `variable-3-2` for *Spooktacular*, and
otherwise plays its next part; a character no rule takes says their
next click line or fidgets, as [above](#what-a-click-is-on). At the dig site, 590, 345 is the charcoal, picture object 7,
which plays `theDigSiteSequencePickUpCharcoal`; 300, 470 is the way to
the boat. A click while a sequence runs does nothing *(inferred)*. On
the viewer's Scenes page, a click does the same.

An item no rule takes has the gang say so, as
[above](#using-an-item): `use-6-at-50-50` at the dig site has Velma
say line 5 in `HD.MMA`. On the viewer's Scenes page, I holds the next of
the items the scene's rules name, or none, for a click to use.

`help-at-445-300` clicks there in [help mode](#help-mode): at the dig
site, on Daphne, Scrappy (person 0) says line 464 in `HD.MMA`, and
`help-at-300-470` has him say the way to the boat's 405. On the
viewer's Scenes page, H starts or ends help mode.

`snack-at-200-360` takes a [Scooby Snack](#scooby-snacks) and clicks
there with it: at the dig site, with `variable-0-2` for two Snacks,
Scooby eats it; with none, Scrappy says line 478. On the viewer's
Scenes page, S takes a Snack, or puts it back, from the one a new game
has. The player knows the pyramid's entrance and the Sphinx's rear by
their records' names, as the stage's table names them, and counts down
variable 18 or 20 there.

The player and the frames draw [the toolbar](#the-toolbar) over the
scene, down as a scene starts and sliding up and down as the game's
does: the items given in their slots, as `item-0 item-4` gives them,
the Snack count, `variable-0-3`, the diary with `flag-4`, and Scrappy
speaking; `toolbar-up` starts with it up. On the viewer's Scenes page,
a click on it works its buttons: the van slides it, Scrappy starts help
mode, the Snack box takes a Snack, a full slot holds its item; with any
of those, a click on the toolbar ends it. The poster and the diary go
to their places, 10 and 11, which the Scenes page opens as the board
and the diary ([screens.md](screens.md)). After
the Snack box's shake, its count shows again. The help cursor plays
Scrappy's wiggle while it is up.

## Sources and checks

- **Where the facts come from:** `Mummy.mms` from the GSP CD, its
  entries' names, classes and records, read with `mms-dump`.
- **The animations' pictures and sounds:** their numbers looked up in
  the resource files with `mmfw-list`, and every animation read by
  `mms-animation` without an error.
- **The main menu button:** clicked in the game by `play` on a fixed
  clock, after the statue is taken, with pictures every 50 ms over the
  next three seconds, once on its own, once with Escape half a second
  after, and once with clicks on the poster and the gang during the
  wait, against a run clicking the poster alone; the sound's length
  from `mma-sound`.
- **The scenes' stills:** the dig site drawn by `mms-scene` and the
  game's own frame there, from a save, compared by eye; the camp, the
  market, the pizzeria and the Sphinx's rear drawn and looked at.
- **The scenes played:** thirty seconds of the dig site captured from
  the game ten frames a second, from a save, each frame's Scooby and
  Fred matched against their animations' pictures at their points, and
  the same thirty seconds played by `mms-scene-play` matched the same
  way.
- **The sequences run:** the dig site's arrival and charcoal, the
  town's fright and the camp's first arrival run by `mms-scene-play`
  and their frames looked at; the films' numbers looked up with
  `mmfw-list`. The charcoal's and the arrival's lines placed in
  `sound.wav` at the times the notes give, each as long as its sound,
  and the sounds' names, from `mmfw-list`, against who says them.
- **The films in sequences:** every sequence with a step 4 read for
  what comes after it; the souvenir stall's flashlight
  (`theSouvenirSequenceWithJosephClickFlashlight`) played by
  `mms-scene-play`, its film's frames matched against `mmf-film`'s, and
  the place it goes to seen to come after the film's 31 seconds.
- **The lips:** the tick's code read, then logged in a run of the game
  in the interpreter (`play`), clicking Fred at the dig site: its
  thresholds, its pictures, its 80 ms and the mouth's layer and point.
  The game's frames from that run, and from one clicking Daphne,
  matched against the mouths' pictures to find where each is drawn.
  The charcoal sequence played by `mms-scene-play` shows Shaggy's,
  Velma's and Fred's mouths there, looked at by eye.
- **How it was checked:** each meaning above was used to play: the exits'
  rectangles were clicked, the pictures' points found the charcoal and
  the napkin, the boat puzzle's weights solved it, and the rug tent's
  rectangle led to its game.

## Open questions

- The fields still open in [the classes](../formats/mms-classes.md#open-questions).

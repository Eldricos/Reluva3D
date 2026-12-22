# Scooby-Doo! Jinx at the Sphinx: the puzzles and games

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scenes.cpp`, `src/engines/scoobydoo/game/screens.cpp`, `src/engines/scoobydoo/pages/scene_page.cpp` · **Checked against:** `Scooby.exe`'s code and the GSP CD's `Mummy.mms` · **Confidence:** from the code unless marked

## Overview

Six places are puzzles or games played on a screen of their own, with
no gang in them: the Sphinx's door, the bottle game at the pizzeria's
soda fountain, the prize machine, the rug game, the pulley puzzle at the
dock and the mini computer. Each names an `ActivityScene`
([mms-classes.md](../formats/mms-classes.md#activityscene-10-bytes-7-entries)):
its background, its music, its buttons and the place it goes back to.
The stage makes each as it makes any place (0x4027c0). The fruit
stall's catching game, place 19, is a seventh, with no `ActivityScene`:
its own record names all it has.

Reluva plays all seven: the Sphinx's door, the bottle game, the mini
computer, the rug game, the prize machine, the pulley puzzle and the
fruit stall, on the viewer's Scenes page. How they went in the hosted
game is in [running.md](running.md).

## How it works

### What every puzzle shares

A puzzle sets the music its `ActivityScene` names, looping, in place of
the place's; one naming none stops it (0x439104, 0x43cb90). Its buttons
are `ThreeStateButton`s, as the board's are
([screens.md](screens.md#buttons)). Leaving goes back to the place its
`ActivityScene` names, by the stage's slot 0x6c, as an exit does
([scripts.md](scripts.md)).

### The Sphinx's door

Place 32, `SceneSphinxDoorPuzzle`, made at 0x403216 and read from
`theSphinxDoorPuzzleScene` by 0x45b5b0
([mms-classes.md](../formats/mms-classes.md#sphinxdoorpuzzlescene-36-bytes-1-entry)).
At the Sphinx's rear, a click on the hieroglyphs with the Poinsettia
Stone, item 11, held runs `theSphinxRearSequenceHieroglyphClickWithPoinsetta`,
whose step 8 takes the stone and step 9 goes to place 32. The puzzle
gives the stone back as it is set up (0x45b69c, 0x430e60), so it is
still held if the puzzle is left unsolved; the game doesn't look
whether it is held already. In the hosted game the call ran with 11 as
the puzzle opened *(confirmed)*.

The level, variable 3, picks a row of `sdpLevels`: ten groups of
symbols, the wall's places, and the Rosetta stone (0x45b6a1).

- **The groups drawn.** On the first visit, the save's scenes seen not
  having place 32, the stone's
  count of the ten groups (3, 4 or 5 by level) are drawn at random, none
  twice, kept in the save's hieroglyphs, and the place is set seen
  (0x45b684 to 0x45b7f2). Later visits use the kept ones.
- **The wall.** The kept groups are put at the wall's places in a new
  random order each time the puzzle is set up (0x45b8f7). Each is a
  button at depth 201, with the arrow cursor, 100.
- **The stone.** It shows the kept groups in the order drawn, at depth
  301, each at the stone's point plus its offset (0x45b1b6). That is the
  order to press them in.
- **Coming in.** The first line, 988, plays; once it ends the second,
  989; then the player plays (0x45c0fa, 0x45c14a).
- **The pointer coming over a group** plays the rollover sound, 1273
  (0x45beae).
- **A press** (0x45c4d0) compares the group's number with the stone's
  next. A right one plays 1272 and stays down (0x45c524, 0x45b520).
  Pressing turns the button off, its byte at +0x28 set to 0 (0x45b57d),
  so it takes no more clicks till the groups are let go. A wrong one
  plays 1271, says one of the two wrong lines, 1005 or 1006, at random,
  and lets every group go, starting the order over (0x45c559 to
  0x45c5b4, 0x45bde0).
- **All pressed** goes to the next state (0x45c5d8). It sets flag 63,
  the door opened, takes the Poinsettia Stone and goes back to place 33,
  the Sphinx's rear (0x45c680). There flag 63 picks the open door.
- **The jar**, button 6, goes back to place 33 as it is (0x45c660).

### The bottle game

Place 25, `ScenePizzeriaFountain`, made at 0x402e81 and read from
`thePizzeriaFountainScene` by 0x454280
([mms-classes.md](../formats/mms-classes.md#pizzeriafountainscene-28-bytes-1-entry)).
The pizzeria's exit to it, the soda fountain behind the counter, is
there only while the Turnbuckles are; the first time, its exit sequence
has them tell the gang about it first.

The level, variable 3, picks a row of `pfLevels`: six bottles, the tune
and the whole tune's sound. The tune is 5, 7 and 9 notes long by level.
Six bottles stand on the counter; the background has them, and each
bottle's animation shows nothing till it is struck, its part 137, with
its note (0x454c21). The pointer over a bottle is cursor 102
(0x454173). The bottles are given no depth, so they keep 0, the one an
animation starts with (0x4066fb); in the hosted game nothing set one
for them, through the whole game *(confirmed)*, where the fruit stall's
crows were set to 401 as it was made. The music stops: `pfActivityScene` names none.

The game is ten states of `BottleGameStateDescription`, each a small
class, in this order (their tables from 0x4799e0):

| State | On entering | Then |
|---|---|---|
| 0 | Hides the pointer. On the first visit, the save's scenes seen not having place 25, says line 9 (0x454b20) | Once the line ends, or at once, 1 |
| 1 | Plays the whole tune's sound (0x454ba0) | Once it ends, 2 |
| 2 | Strikes the tune's first bottle (0x454c10) | Once no bottle rings, the next, by its number in the list; after the last, 3 (0x454c70) |
| 3 | Shows the pointer (0x454d10) | A bottle clicked is struck: the tune's next goes on, the last to 6; any other to 4 (0x454d30) |
| 4 | Hides the pointer (0x454e20) | Once no bottle rings, 5 (0x454e40) |
| 5 | Says line 11 (0x454e80) | Once it ends, 2: the tune is struck again |
| 6 | Sets variable 21 to 1 if it is 0, the game won; hides the pointer (0x454ed0) | Once no bottle rings, 7 (0x454f20) |
| 7 | Says line 10 (0x454f60) | Once it ends, 9 |
| 8 | Says line 636 or 637, picked at random (0x454fb0) | Once it ends, goes back to place 24 (0x455070) |
| 9 | Goes back to place 24 (0x4550a0) | |

The jar, button 7, goes to state 8 from every other state (0x454bf0,
0x454520, 0x454560, 0x454dfb). Escape is the game's event 6. It stops
the line or the sound in the states that wait on one, and so goes on
(0x454560, 0x455050). In states 3, 4, 6 and 9 it leaves at once, with
no line (0x454dd7, 0x454520), and while the tune is struck it does
nothing (0x454bf0). In the hosted game, Escape in state 0 started the
tune at once, in state 1 began striking it, in state 2 did nothing, and
in state 3 went back to the pizzeria *(confirmed)*.

Back at the pizzeria with variable 21 at 1, its sequence for coming in
from the game gives the clue and sets the variable to 2
([sav.md](../formats/sav.md#the-variables)).

### The mini computer

Place 37, `SceneMiniComputerGame`, made at 0x403443; its record is read
by 0x4515e0
([mms-classes.md](../formats/mms-classes.md#minicomputergamescene-72-bytes-1-entry)).
At the Sphinx's rear, clicking Starry runs
`theSphinxRearSequenceClickOnStarry`, which goes to place 37. The
player puts eight landmarks in the eight boxes, tallest at the left.

- **The landmarks.** Variable 3 picks a row of `mcLevels`, ten
  landmarks. Eight are drawn at random, none twice, on every visit,
  and ranked 0 to 7 in the order of their records' ranks: rank *n*
  goes in box *n* (0x451883 to 0x451a01). Nothing of it is kept.
- **The screen.** The landmark shown, the first drawn to start, is
  centred on 316,220 at depth 201, and takes a click (event 8, cursor
  159). The arrows, 9 and 10, show the one before or after, round from
  the last to the first, with 1197 or 1201. A box, events 0 to 7,
  shows its highlight, 615, at depth 301 while the pointer is over it,
  and takes clicks over that picture's whole box (0x4512f0, 0x451340).
- **Picking up.** A click on the landmark shown, or on a box with one
  in it, picks it up with 1198; the cursor becomes the landmark's,
  108 to 137 (0x4529fc, 0x452a65). Taken from the screen, it stays in
  its box till put elsewhere.
- **Putting down** in a box (0x4520d0), with 1199: the landmark leaves
  the box it was in. What was in the new box is pushed right, round
  from the last to the first and past the locked boxes, and on along
  till one is free or the walk comes back round.
- ***Test Data***, 11, with 1202: each box holding its own rank is
  locked, taking no more clicks; each holding another is emptied; an
  empty box fails too (0x452ba5 to 0x452bce). All right is solved;
  else one of lines 33 and 35, picked at random, and play goes on: 33
  is "That's not quite it. Remember, the tallest goes first, the
  shortest goes last.", 35 "Sorry, that's not it. Try again!", by a
  speech-to-text program.
- **Idle lines.** With no click for 33 seconds, line 32 or 34 at random,
  over whatever is being said (0x4528e0): a counter of 30000 less 30 an
  update, and the updates come each 33 ms. In the hosted game they came
  30 a second, and the first idle line 33.1 s after play began
  *(confirmed)*.
- **Its +0xcc** is set to 1 as state 1 ends and 2 as state 2 ends
  (0x452c83, 0x452d53); no code was found that reads it.

The game's six states (0x452420 to 0x4525d0):

| State | On entering | Then |
|---|---|---|
| 0 | Hides the pointer; a picture over the whole screen takes the clicks. On the first visit, the save's scenes seen not having place 37, says line 31 (0x452820) | Once it ends, or at once, 1 |
| 1 | Playing, nothing held; the idle count starts again (0x452990) | Clicks as above |
| 2 | Holding a landmark, with 1198 (0x452c90) | A box puts it down, back to 1; the arrows and *Test Data* do nothing |
| 3 | Hides the pointer, the clicks taken again; says line 36, and sets variable 22 to 1 if it is 0 (0x452d60) | Once it ends, 5 |
| 4 | Plays 1200, the jar's, on the lines' channel (0x452df0) | Once it ends, 5 |
| 5 | Goes back to place 33 (0x452690) | |

The jar, 12, goes to 4 from every state but 4. Escape, the game's
command 5, leaves at once in states 1 and 2, and cuts the line or the
sound short in 0, 3 and 4, which then go on (0x452650, 0x452640).
Back at the Sphinx's rear, its sequence gives the patch and sets
variable 22 to 2 ([sav.md](../formats/sav.md#the-variables)).

### The rug game

Place 23, `SceneRugBoothGame`, made at 0x4035b6; its record is read by
0x458af0
([mms-classes.md](../formats/mms-classes.md#rugboothgamescene-12-bytes-1-entry)).
Behind Joseph's tent, place 22, the player turns rugs over two at a
time to find the pairs: a memory game.

- **The rugs.** Variable 3 picks a row of `rbgLevels`: the ropes,
  drawn at depth 201, and 6, 8 or 10 rugs, each made twice. Each of
  the 12, 16 or 20 takes one of the level's places at random, none
  twice, on every visit (0x458e3f to 0x4590f4). A rug is its
  animation at depth 301, placed at its place, hanging face down with
  part 2; the cursor over one is 159.
- **Turning.** A click on a rug face down turns it over with part 152;
  a click on the one just turned does nothing (0x459300). The second
  of two turned compares their pairs' numbers and waits till both have
  stopped turning, 2328 ms of their frames: a pair is matched, two
  that differ turn back with part 153 and take clicks again once it
  stops. Other rugs take clicks meanwhile, and more pairs may wait at
  once (0x4599a0). On screen, 152 ends on the rug's face and 153 on
  its back.
- **The piles.** A matched rug plays its pile's part, 154 for the
  first of its pair and 155 for the second (0x459430). At its cue 5
  it moves to its pile's point, which starts at 0, 0 and goes up by
  the pile's step, 5 pixels, after each, one deeper than the last
  (0x458a10); the pile's place is in the parts' own points. Turning
  plays 1229, landing 1228, from the animations.

The game's four states (0x4598b0 to 0x459b08):

| State | On entering | Then |
|---|---|---|
| 0 | Hides the pointer; a picture over the whole screen takes the clicks. Says line 663 on the first visit, the save's scenes seen not having place 23, else 664 | Once it ends, 1 |
| 1 | Shows the pointer | Clicks as above; once every rug is matched and has stopped, 2 |
| 2 | Hides the pointer; plays nothing. On leaving it, sets variable 24 to 1 if it is 0 | At once, 3 |
| 3 | Goes back to place 22 (0x459790) | |

The jar, 21, goes to 3 from states 0 and 1, so leaving that way sets
no variable. Escape, the game's event 20, cuts the line short in
state 0 and leaves in state 1 (0x4594f0, 0x459970). No line plays for
a match, a miss or the win. Back at the tent, its sequence gives the
clue and sets variable 24 to 2 ([sav.md](../formats/sav.md#the-variables)).

### The prize machine

Place 26, `SceneRedemptionGame`, made at 0x403146; its record is read
by 0x4560a0
([mms-classes.md](../formats/mms-classes.md#redemptiongamescene-104-bytes-1-entry)).
From the pizzeria, place 24. A coin starts the light going round the
board's 28 bulbs; *Stop* with it on a corner wins the prize in that
corner's window.

- **The windows.** The scarab at the top left, the cheeseburger at the
  top right, the sandburger or the sand statue, one at random each
  set-up, at the bottom right, and the Scooby Snacks at the bottom
  left, each drawn at its point at depth 201 unless its flag, 80 to 83
  in that order, says it was won (0x4562b8 to 0x45687f).
- **The coin**, item 3, goes in by a click in the slot's box, 128,340
  to 286,402, which shows the coin's cursor, 141, while it is held.
  With 1254 it is taken and flag 89 set, and from then on every visit
  starts with the light, coin or none (0x457900, 0x4574d5). With no
  coin and none spent, the slot's cursor is 159, the coin sign blinks
  with part 178, and a click there has Shaggy say 14 in `HD.MMA`, when
  nothing is being said (0x4579a0).
- **The light.** Variable 3 picks the lights: `RGlightsSpooky`,
  `...Spookier` or `...Spooktacular`, 125, 83 or 71 ms a bulb. A game
  starts with part 191's flashing, then goes round with 179 or 180, a
  way at random each time (0x457a90). Its cues tell the scene where it
  is: 1 to 4 the corners from the top left clockwise, 5 the bulb after
  each, between two (0x456a06, 0x4299e0).
- ***Stop***, with 1243, holds the light where it is (0x457af0). On a
  corner whose window still holds its prize the lights flash with 189
  and the prize is won; between two, or at an empty window, 1255 and a
  new game. A prize won sets its flag; the Snacks add six to variable
  0, at most 99; the scarab sets flag 84 and goes back. Its animation
  plays at depth 1201, the pointer hidden till it ends; Escape cuts it
  short (0x457cc0, 0x457e20).
- ***Stop*'s cover**, a picture in front of it at depth 32767 that
  takes its clicks (0x456cbb), is put up by states 0, 1 and 5 and taken
  down by 4 (0x457786, 0x457a03, 0x457c46, 0x457bd3); the rest leave it.
  So a game started by a coin, through 0 and 3, has it up till *Stop*
  takes clicks, and one after a prize, through 6, 7 and 3, has it down.
  In the hosted game a coin went through states 0, 3 and 4 *(confirmed)*.
- **All four won**, the scarab last or not: *Stop* is taken away, flag
  85 set, and the lights play 190 before the game goes back (0x457e70).
- **Idle.** With no event for 1000 of its 33 ms updates, about 33
  seconds, Scooby says 28 again (0x457bf0).

The game's ten states (0x4571a3 to 0x4574d3):

| State | On entering | Then |
|---|---|---|
| 0 | Hides the pointer, everything covered; Scooby says 28 | The lights' parts at random; once the line ends, 3 |
| 1 | No coin: the slot's cursor 159, the sign blinking | The lights' parts at random |
| 2 | The coin held: the slot's cursor 141, the sign blinking | A click in the slot, 0; leaving it, the coin goes in |
| 3 | The lights play 191 | Once it waits, 179 or 180, and 4 |
| 4 | *Stop* takes clicks | *Stop*: 5 between corners, else 6 |
| 5 | 1255 | 3 |
| 6 | The lights play 189, or with the window empty, 5 | 7 |
| 7 | Hides the pointer; the prize given, its animation played | Once it ends: 9 for the scarab, 8 for the fourth, else 3 |
| 8 | Takes *Stop* away; flag 85; the lights play 190 | Once it waits, 9 |
| 9 | Goes back to place 24 | |

The jar, 2, goes back from every state but 0, 7 and 8, which a picture
over the whole screen covers. Escape, the game's event 3, cuts the
line short in 0, 2, 5 and 6, the prize's animation in 7, and goes back
in the others (0x457570). No state reads the first visit. In 5 and 6
the lights' 1255 or 189 play on, the line not waiting for them
(0x4545a0).

### The pulley puzzle

Place 29, `SceneBoatPuzzle`, made at 0x446020; its record is read by
0x447f80
([mms-classes.md](../formats/mms-classes.md#boatpuzzlescene-40-bytes-1-entry)).
At the dock, place 28, Ishmael is down in the hold: the player puts
fish from four baskets in the barrels till each balances its
counterweight, and the rope lifts him a stage for each.

- **The set.** Variable 3 picks a row of `bpLevels`, and one of its
  three sets is drawn at random each time (0x4480a7): the fish in each
  basket, ¼, ½, 1 and 2 lb, and the counterweights, one barrel for
  each, 3 to 5. In every set the fish weigh just what the
  counterweights do, so every fish is needed. The first visit, the
  save's scenes seen for place 29, changes nothing.
- **Taking a fish.** A click asks the barrels, then the baskets, for a
  fish under the pointer: in a barrel any fish there, not only the top
  one; in a basket one that is on the basket's picture too
  (0x448f40, 0x447450, 0x4468d0). It plays 1190, and the cursor is the
  fish's own, 104 to 107, its picture hidden. A fish taken from a
  basket stays in the basket's list (0x4468d0), so the others keep their
  places, with a gap where it was.
- **Putting it down.** A click on a barrel's drum, layer 4 of its
  animation, puts it in, with 1191, stacked up from the drum's point
  by 5 a fish, centred and standing on it; a fish goes back to a
  basket only of its own weight (0x449020, 0x447280, 0x446930), and
  there to its own place: by where it is in the list, counting those
  taken out, the last first (0x446970). A
  barrel heavier than its counterweight takes no more, and the fish
  stays held. Every fifth fish put down, wherever, Ishmael says line
  25, part 95.
- **The barrels** have three heights, lighter, balanced and heavier,
  not one a pound. Each fish in or out compares the barrel's fish with
  its counterweight, and a change plays one of its parts, 88 to 93;
  the barrel takes no clicks till the part's cue at its end
  (0x447170). Coming to heavier, Ishmael says line 24, part 94;
  coming to balanced, line 27, part 96. The barrel's fish and its
  counterweight's label, at layer 83 and 3, 19 on, move with it.
- **The rope** goes up a stage for each barrel balanced more than it
  is at, and down for each fewer, a part each, from its `Label` lists
  (0x448790). Ishmael hangs from its layer 5, 35, 137 below.
- **Idle.** With no click for 30 seconds, Ishmael gives a hint: part
  241 the first time, then 242 or 243 at random (0x448ef9).

The game's six states (0x4488ea to 0x448a96):

| State | On entering | Then |
|---|---|---|
| 0 | Hides the pointer; a picture over the whole screen; says line 22 | Once it ends, 1 |
| 1, 2 | Nothing held, or a fish held; the idle count starts again | Clicks as above; all balanced, 3 |
| 3 | Hides the pointer, the screen covered | Once the rope is at the top and Ishmael's part has ended, 4 |
| 4 | Ishmael, let go by the rope, climbs out with part 97 | Once it ends, 5 |
| 5 | Sets variable 23 to 1 if it is 0, and goes to place 27, the boat trip (0x448b80) | |

The jar, 0, goes back to the dock, place 28, setting nothing.
Escape, the game's event 5, cuts the line short in state 0, goes back
to the dock in 1 and 2, and wins at once in 3 and 4 (0x448810,
0x4487f0, 0x448b70).

### The fruit stall

Place 19, `SceneFoodFight`, made at 0x403984; its record,
`theFoodFightScene`, a row of each kind, is read by 0x44bc40
([mms-classes.md](../formats/mms-classes.md#foodfightscene-10-bytes-1-entry)).
From the market, place 21. Scooby walks after the pointer with a
basket on his head while two crows throw fruit at him from the stall's
awning; each caught is a Scooby Snack. It has a single state: a 20 ms
tick runs it all, and the animations' cues (0x44d240).

- **The opening line**, 345, plays as it starts; Scooby already
  follows the pointer, but no crow flies till it ends or Escape cuts it
  short (0x44d750).
- **Scooby** walks toward the pointer's x, his left edge to it, kept
  on the screen, 0.3 pixels a millisecond; his y never changes. Once
  set off he walks the whole distance, unless the pointer goes the
  other way; close enough, he stops on it. His parts: 2 standing, 60
  walking left and 61 right, each replayed by his way at its end
  (0x44b180, 0x44b340).
- **The crows** take turns, left then right, with no chance in it: one
  flies once the last flight is at least 4, 3 or 2 s ago by the level,
  if it isn't still flying (0x44d3b2). At its flight part's end (part
  49 for the left, 1660 ms; 47 for the right, 2241 ms) it throws the
  next fruit of eight, in turn, from 249,152 or 402,136, and flies off.
- **A fruit** gets a speed upward of 300 to 500 pixels a second and
  one sideways of 5 to 10, or 2 to 8, pixels a tick, at random, and
  falls under gravity of 1000 pixels a second a second; off the
  screen's sides it bounces (0x44aef0). On the ground it splats, part
  57, with its sound, and goes.
- **Catching.** Each tick, a fruit whose box overlaps the basket's, 5,
  10 to 60, 30 from Scooby's point, is caught, flying or splatting:
  variable 0 goes up by one, at most 99, and the counter shows it; a
  catch line plays, the next of six, if no line is playing, and the
  next of three sounds if none of them is (0x44d294 to 0x44d569). A
  miss costs nothing.
- **The end.** The five crows on the ropes take a turn each 10, 7.5 or
  5 s by the level: the first flies off with part 62, and at its next
  turn goes, so two turns a crow. With the last gone, the game goes
  back to place 21 (0x44bad0): 100, 75 or 50 s of play. The jar and
  Escape, once playing, go back at once. Nothing but variable 0 is
  kept; no flag, and not the scenes seen.
- **The pointer** is the arrow only over the top 100 rows, where an
  `InvisibleHotspot` gives it (0x44ce33), and the jar's cursor over the
  jar; elsewhere none is drawn, Scooby following it instead, as the
  hosted game showed *(confirmed)*.
- **The fruit's animations**, `FFfruit_01` to `08`, each have four
  parts: 1, empty for 13 frames and then the fruit standing still, 55,
  the fruit standing still with its cue, 56 spinning and 57 splatting.
  The game plays only 56 as a fruit is thrown and 57 as it lands
  (0x44b529 to 0x44b5c0) *(from the code)*.

## In Reluva

`readDoorPuzzle()`, `readBottleGame()` and `readMiniComputer()` read
the three, with their `ActivityScene`s, for a level.
`DoorPuzzlePlayer` plays the door, keeping the flags, the item and
the groups drawn in the scene player it is opened from, and gives the
stone back as it opens. On the viewer's
Scenes page, a sequence going to place 32 opens it, with its music; its
sounds play as effects. Leaving goes to place 33's scene, as the game
picks it. Each time the page opens the puzzle it draws a new wall order.

As on the board, a group pressed shows its held picture while held, and
keeps it once pressed right.
Clicks on the groups before the two lines on coming in have ended are
ignored: the lines' states (vtable 0x47a2f8, made at 0x45c101) take
only buttons 5, which stops the line (0x41c410), and 6, which leaves
(0x45bff0). The playing state takes the groups, 0 to 4 (0x45c4d0).

`BottleGamePlayer` plays the bottle game as its states do, waiting on
each line and note for as long as its sound lasts. A sequence going to
place 25 opens it on the Scenes page, as the pizzeria's exit to the
fountain does; the page's own record of the places seen tells it the
first visit. A bottle is clicked where its animation's first picture
shows when struck, a box with no see-through pixels: in the hosted
game a click struck the green bottle at 14, 200 and 58, 101 and not at
13, 200 or 58, 100, the box's edges to the pixel, and clicks between
two bottles' boxes struck none *(confirmed)*. How the game makes the
area from the animation (0x42fab0) wasn't traced. Backspace, the
game's Escape on the page, is its event 6.

`MiniComputerPlayer` plays the mini computer, opened on the Scenes page
by a sequence going to place 37, as clicking Starry at the Sphinx's
rear does. The idle lines come after 33 seconds of the page's time.

`RugGamePlayer` plays the rug game, opened on the Scenes page by a
sequence going to place 23, as the tent's way behind Joseph does. A
rug is clicked where its animation's first picture shows, on its
pixels and not its box: in the hosted game a click on the bottom row
of a rug's picture turned it over, and one a row lower, in the gap
between its tassels, or on the see-through top beside its hook, did
nothing *(confirmed)*. Its area in the code (0x458640) wasn't traced.
While the line on coming in plays, the cover over the screen takes the
jar's clicks too: in the hosted game, clicks on the jar during the
line did nothing, even once it had ended, and one after it went back
*(confirmed)*.

`PrizeMachinePlayer` plays the prize machine, opened on the Scenes page
by a sequence going to place 26. The lights and the coin sign are drawn
at depth 0: a visual's depth starts at 0 (0x4066fb) and changes only
by 0x406250, which the scene calls only for the prize's animation
(0x457087). The coin goes in by a click in the slot, with no picking
up and dropping: in the hosted game, with the coin among the player's
items, a click there took it and the game began; without it, Shaggy
said his line *(confirmed)*.

`PulleyPuzzlePlayer` plays the pulley puzzle, opened on the Scenes
page by a sequence going to place 29. The game reads the mouse button
each 33 ms, taking it down after it was seen up as a click (0x448da0);
the page takes its clicks as they come, so none is lost between two
reads. In the game, a drop lost so leaves the fish held, and then
every basket but its own and every barrel too heavy refuse it: what
the *Spookier* run saw as the puzzle no longer taking clicks
([running.md](running.md)) *(inferred)*.

`FruitStallPlayer` plays the fruit stall, opened on the Scenes page by
a sequence going to place 19, Scooby following the page's pointer. It
runs the game's 20 ms tick on the page's time, and shows no pointer
below the top band.

## Sources and checks

- **The code:** the door's reader (0x45b5b0 to 0x45b9ff), its state's
  click handler (0x45c4d0) and its next states (0x45c660, 0x45c680).
  The bottle game's reader (0x454280), its bottles (0x454010) and its
  ten states (0x454b20 to 0x4550a0, by their tables from 0x4799e0).
  The mini computer's reader (0x4515e0) and its six states. The rug
  game's reader (0x458af0), its rugs (0x458640) and its four states.
  The prize machine's reader (0x4560a0) and its ten states. The pulley
  puzzle's reader (0x447f80), its baskets, barrels and rope, and its
  six states. The fruit stall's reader (0x44bc40) and its tick
  (0x44d240), Scooby's walk, the fruit's flight and the timer.
- **The data:** `theSphinxDoorPuzzleScene`, `thePizzeriaFountainScene`
  and their records in `Mummy.mms`, read with `mms-dump`.
- **Drawn on the Scenes page:** the puzzle opened from the Sphinx's rear
  by `theSphinxRearSequenceHieroglyphClickWithPoinsetta` shows its wall,
  its stone and its jar where the game's records put them. The bottle
  game, opened from the pizzeria's exit, says its line, plays the tune
  and strikes it, and played back at *Spooky* sets variable 21. The
  mini computer, opened by clicking Starry, shows its landmarks and
  boxes as the game does; played at *Spookier*, the boxes fill tallest
  at the left, a test with two boxes swapped empties just those two.
  The rug game, at *Spooky*, hangs its twelve rugs on the ropes, turns
  two over to their faces and back, and with all six pairs found
  stacks them on one pile at the bottom, sets variable 24 and goes
  back to place 22.
  The prize machine, at *Spookier* with the coin held, takes it, and
  stopped as the light came to each corner gives its four prizes: the
  Snacks, the sand statue, the cheeseburger and the scarab, each with
  its animation, then breaks down and goes back to place 24.
  The pulley puzzle, at *Spookier* with the counterweights 5½, 8, 7½
  and 4 drawn, puts its 22 fish in the barrels, which go down
  balanced one by one as the rope lifts Ishmael, who climbs out; then
  variable 23, and on to place 27.
  The fruit stall, at *Spooky*, says its line, then over 100 s of
  crows throws its fruit, ten caught with Scooby kept under the first
  in the air, and goes back to place 21 with the last crow on the
  ropes gone.
- **The hosted game,** run by `reluva-tool scoobydoo play` from saves
  made at places 25 and 23: one click each run, as the bottles and
  rugs first take them, at a bottle's or a rug's edges and just off
  them, struck or turned over as told by the sound and the shots.
  Escape in each of the bottle game's first four states, and the jar
  clicked during the rug game's line, with `-watch` on their states'
  code; and from a save at place 26, the prize machine's slot clicked
  with the coin and without. The mini computer left idle from a save
  at place 37, with `-watch` on its update, and the fruit stall with
  the pointer in and below its top band.
- **Unit tests:** `scoobydoo.unit.scripts`, cases *door puzzle*,
  *bottle game*, *mini computer*, *rug game*, *prize machine*,
  *pulley puzzle* and *fruit stall*, on scripts built in the test.

## Open questions

None.

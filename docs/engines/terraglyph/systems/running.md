# TerraGlyph: running the game's own program

> **Status:** partial · **Code:** `src/engines/terraglyph/host/game_process.cpp`, `src/engines/terraglyph/host/player.cpp`, `src/engines/terraglyph/tools/run.cpp`, `src/engines/terraglyph/tools/play.cpp` · **Checked against:** the English GSP CD's program, running in Reluva's x86 interpreter · **Confidence:** confirmed unless marked

## Overview

Phantom of the Knight is run as its own program, `Scooby.exe`, in
Reluva's x86 interpreter, with Bink's library, `binkw32.dll`, loaded
beside it, and Windows, DirectX and WinMM stood in for
([PLAN.md](../PLAN.md#decisions)). This page says how the two are
loaded, what drives they see, and how far the program gets.

## How it works

### What the program calls

The program imports 205 functions:

- DirectDraw (`DirectDrawCreate`), DirectSound, and DirectInput
  (`DirectInputCreateEx`);
- WinMM, IMM32, WINSPOOL, SHELL32, ADVAPI32, GDI32, USER32 and KERNEL32;
- 11 from Bink's library.

Bink's library imports 100, its sound going through WinMM's `waveOut`.
Each is now stood in for
([windows.md](../../../common/x86/windows.md),
[dsound.md](../../../common/x86/dsound.md),
[wave-out.md](../../../common/x86/wave-out.md)). The printing functions
are there only for the program to find no printer.

### How far it gets

In order (the frames with no input):

1. It reads its settings, checks that it's the only copy running
   (a semaphore, then `FindWindowA`), and makes its window. It then
   takes the screen with DirectDraw, sets up DirectSound and its four
   streams, and DirectInput's keyboard and mouse.
2. It opens the art file, `TGIFILE.ART`, after trying `C:\TGIFILE.ART`
   and `D:\Scooby\TGIFILE0.ART`. It then opens `sfx.dat`, `voice.dat`
   and `music.dat`, each tried on C: first.
3. It plays three films, then shows the title:
   - `BK.026`, The Learning Company's logo, from frame 13;
   - `BK.027`, Warner Bros.' "under license by", from frame 419, after
     it reads `object.ini`;
   - `BK.028`, TerraGlyph's logo, from frame 468: its name in black on
     red, then wiped to white from the top and the bottom, two frames
     of it at 12 a second, then the name on white;
   - the title, "Scooby-Doo! Phantom of the Knight", which is no film
     but a room (`ROOM_Title_Screen`, with `OBJ_TITLE_FRED` and the
     others), held for 324 frames (0x42650b).
   Which film is which was seen in the films decoded by FFmpeg as well
   as in the run.
4. It shows the Guest Book, where a player signs in: the book, the
   alphabet and digits to spell a name with, *Sign In*, *Quit* and
   *Play*. With Escape pressed at frame 700, it's there by frame 721;
   played in real time, about 44 seconds in. A name is spelt by
   clicking its letters.
5. *Play*, with a name, has Shaggy say so (`Sign_In.SHAGGY.Click_Play`,
   by 0x423d60), writes the player's save, and shows the difficulty:
   *Spooky*, *Spookier* and *Spooktacular*. With none, he asks for one
   (`Type_Name_Idle`). The save is `<name>.sav` (`%s%s%s.sav`,
   0x422fd1) in `My Documents\The Learning Company\Scooby-Doo(TM),
   Phantom of the Knight(TM)\`, the folder from
   `SHGetSpecialFolderLocation`.
6. Choosing one plays the opening film, `BK.001`: the gang in the van,
   by night.
7. The first room is the castle's drawbridge (`ROOM_P01_Drawbridge`),
   about two minutes in. Four flags fly on the castle and four on
   poles below; a click on a pole's flag turns it to the next, in the
   order blue-green, green-yellow, red-yellow, checks. Which flags fly
   is chosen at random as the room starts, from the program's own
   clock (0x4049af). With the poles' flags made the same as the
   castle's, the drawbridge comes down. A flag takes no click while
   it's turning, about a second: a second click a second after the
   first did nothing, one two seconds after turned it. A turn is the
   old flag lowered and the next raised (0x427490), and of their
   steps only the first, the flag at the pole's foot, has a hit area,
   so for the rest the pointer finds nothing to click *(from the
   code)*. Two of the four flags, as they fly, have a hit area in only
   one step of four; in Reluva, with the pointer held on one, the
   pointer found it in about a quarter of the frames, and some clicks
   on it missed *(confirmed)*. Nor does a flag take any click until
   the gang have said what the flags are for ("If we match the flags
   down here to those up there..."), from 5 s to 20 s after the room
   came, and the pointer isn't shown till then: in new games with the
   opening film watched through, a click 1 s, 3 s, 7 s or 12 s after
   the room came did nothing, and one at 19 s, 29 s or 42 s turned the
   flag. Escape skips the lines: in eight new games that pressed it as
   the room came, a click 0.2 s to 11 s later always turned the flag.
   That's the room's opening lines, which every room has the same way
   (0x40b490): a moment after the room starts, they're begun with the
   pointer's input turned off (0x40b546, 0x40b475), and it's turned on
   again when they end (0x40bab5) or Escape skips them (0x40b4f6), so
   every room with opening lines takes no click till then *(from the
   code)*. The original does the
   same, in a longplay of it: its pointer appears as the lines end,
   17.5 s after the room came, and the player's first flag turns a
   moment later *(confirmed)*. This and what follows
   were checked against a published walkthrough *(published)*.
8. The fallen door is the way on (`OBJ_P01_TO_P04`, to
   `ROOM_P04_Town`). Clicked, it writes `[Exits]` to the save and has
   the gang say a line, that they won't go *(inferred)*, and the
   toolbar comes up: *Main Menu*,
   Scooby, the Scooby Snacks, the suspects, the clues and the van. A
   snack from the box given to Shaggy (or Scooby) closes it; the door
   clicked again, the gang walk through into the town.
9. From the town, the door under "Joust for Fun" leads into the castle's
   hall of doors (`ROOM_P11_Room_Of_Doors`). From there: the middle door
   to the armoury (`ROOM_P20_Kings_Armory`), where a feather duster by a
   knight's leg goes into the toolbar; the right-hand arch to the
   throne room (`ROOM_P10_Throne_Room`), with Jane's film, where the
   duster is given to her; and, once the jester has appeared and been
   clicked, the left door to the dining room (`ROOM_P12_Dining_Room`),
   where Maria's trays are balanced with bowls and cups picked up and
   put down by clicks. Balanced, the dining room's table is shown, and
   Maria is added to the suspects (`Suspect0=MARIA`, `MariaPuzzle=Yes`).
10. In the dining room, the lid on the table shows a film of Shaggy and
    Scooby eating, and leaves a gnawed cheeseburger in the toolbar
    (`OBJ_INV_BURGER`). The mug of fizzy drink starts the game that
    earns Scooby Snacks (`ROOM_P31_KST`); the inventory's `Snacks`
    counts them (8 after two rounds). The curtained door at the back
    leads to the kitchen (`ROOM_P13_Kitchen`), where Ewan asks three
    questions and, answered right, joins the suspects and leaves the
    door to the storage room open (`ROOM_P17_Kitchen_Storage`). There,
    the shield is taken, and the screwdriver on a chest; the door, which
    shuts behind the gang, opens with the screwdriver as the pointer,
    back to the kitchen.
11. From the throne room, the arch on the right leads to the second
    arena (`ROOM_P14_Arena2`), where Brad lies in a heap of armour. A
    click on the heap shows him close up (`ROOM_Brad_SPOOKY`); with
    its pieces pulled off one by one he stands up in the armour
    and joins the suspects. Given the shield, he lets
    the gang have the mirror (`OBJ_INV_MIRROR`).
12. The arch at the back of the dining room leads to the Royal Gallery
    (`ROOM_P07_Royal_Gallery`). The mirror, used on the big mirror
    there, is put in by Shaggy, and the big mirror swirls. The way
    through it (`OBJ_P07_TO_P08`) is turned on only as the gallery is
    entered, once the mirror has been had and is no longer in the
    toolbar (0x416abb), so the gang have to leave and come back. Then,
    clicked, the mirror brings up the toolbar, like the fallen door;
    snacks given to Shaggy close it, as many as the level plus 2, two
    here (0x4168a8), and clicked again it takes Shaggy,
    Scooby and Velma into the magic mirror room
    (`ROOM_P08_Magic_Mirror_Room`). There, four buttons show four
    cameras; the fourth shows a wizard touching four skulls on a shelf,
    from left to right, staying longest on the first, and the save then
    has `SkullMovie=Yes`. The save's `SkullCombo0` to `3` were 3, 1, 1
    and 2 in this game: how many times each skull is to be turned
    *(confirmed)*: turned so, they open the library's way to the
    wizard's bedroom (step 18). The other cameras show Brad's heap of armour, an old
    woman pouring something over Ewan asleep on a cauldron, and a black
    knight carrying off a lady in a pointed hat. The big mirror leads
    back to the gallery.
13. Back in the hall of doors, the jester, clicked, says his poem to
    Fred and Daphne and joins the suspects (`Suspect3=JESTER`). The poem
    is a film, `BK.057`, or `BK.054` when he's met in the royal gallery
    (0x412b18, 0x41083f); in a longplay, met as the blue ball is found
    below the balcony (step 16), the original plays `BK.057`
    *(confirmed)*. Sung, it thanks the gang, and tells them that while
    the Black Knight moves the throne, "one way down is by the silver
    man", as speech recognition heard the films' sound, three of
    Whisper's models alike (small, medium and large) *(inferred)*.
    Only then does the red ball lie on the gallery's floor: the gallery
    shows it while it hasn't been found and the jester is among the five
    suspects (0x416b1c, by the names at 0x40a930). Clicked, it is found
    (`RedBallFound=Yes`, 0x41653d), and the jester turns up in the
    gallery; the ball isn't in the toolbar, and `RedBallTaken` is `Yes`
    by the next save: the jester takes it. He takes each ball found as
    the gang next meet him (0x412b80), and there are a blue and a yellow
    one too: the blue is handled by the princess's bedroom
    (`ROOM_P29_Princess_Bedroom`), the yellow by the hedge maze's rooms.
14. In the town, the round house with pink shutters is the gardener's
    house (`ROOM_P05_Gardeners_House`). The crest above its barred gate
    shows a lion, a bush, a stag and a dragon. Clicked in the order the
    save's `CrestSequence0` to `3` give, counting the bush 1, the stag
    2, the lion 3 and the dragon 4 (0x40fb20), it saves
    `CrestPuzzle=Yes` and the bars go; four clicks in another order
    leave it unsolved. This game's order was 2, 3, 1, 4: stag, lion,
    bush, dragon. Through the gate is the garden (`ROOM_P06_Garden`),
    and from there the hedge maze (`ROOM_Hedge_Maze`), crossed by
    Shaggy on a unicycle with Scooby on his shoulders, one junction at
    a time, with a pointer on each open side.
15. The maze's centre (`ROOM_P23_Maze_Center`) has rusty shears on a
    bench (`OBJ_INV_RUSTY_SHEARS`) and a fountain. In the fountain a
    fish guards four tokens; the cheeseburger, used there, draws it
    away and the tokens are taken (`OBJ_INV_TOKENS`). From the centre,
    the "Balcony" sign leads back into the maze, and on through it to
    below the balcony (`ROOM_P27_Below_Balcony`), a wall of thorny
    vines with an "Employee Entrance" sign. That leads to a hole in
    the wall (`ROOM_P27A_Below_Balcony_Door`), with the blue ball on
    the ground. Found (`BlueBallFound=Yes`), it brings the jester, who
    takes it when clicked (`BlueBallTaken=Yes`).
16. The hole in that wall leads into the dining room. The tokens buy
    a sports bottle in the souvenir shop (the bottles under its "4
    tokens" sign; the shop's way out is at its left edge). In the
    kitchen, the bottle filled from the green puddle is full of
    grease (`OBJ_INV_BOTTLE_FULL`). The purple door in the hall of
    doors leads to the king's armoury (`ROOM_P20_Kings_Armory`), and
    there the grease, used on the big knight on the right, lets Fred
    slide his pedestal off a lit hole. Below is a cave
    (`ROOM_P18_Storage`), and beyond its arch a room with a coil of
    rope (`OBJ_INV_ROPE`).
17. In arena one (`ROOM_P09_Arena1`, the throne room's left doorway),
    the rusty shears used on the grindstone come out sharp; with them,
    Scooby cuts the thorns below the balcony, and the vines lead up to
    the castle balcony (`ROOM_P26_Castle_Balcony`). Its door on the
    right leads to the wizard's library (`ROOM_P25_Wizards_Library`),
    and the lit doorway left of that door to the princess's bedroom
    (`ROOM_P29_Princess_Bedroom`).
18. In the princess's bedroom, a click on the chest of drawers gives
    the spell book (`OBJ_INV_SPELL_BOOK`). Used on the library's
    bookcase, it turns into a shelf of four skulls
    (`ROOM_Wizards_Skull`): the first turned three times, the second
    once, the third once and the fourth twice (the save's
    `SkullCombo`), and the save has `SkullPuzzle=Yes` and the gang are
    in the wizard's bedroom (`ROOM_P24_Wizards_Bedroom`). The wizard,
    clicked, takes Scooby into his game (`ROOM_P30_WFR`, below), joins
    the suspects (`Suspect4=WIZARD`) and gives a clue, a pizza coupon
    covered with grease. Back in his bedroom Scooby holds a scroll:
    clicked, it's the maze map (`OBJ_INV_MAZE_MAP`).
19. Used in the maze, the map shows the garden, the well, the
    fountain and the castle; the well's picture leads to the well
    (`ROOM_P22_Well_In_Maze`), with the yellow ball on the ground. Found,
    it's taken by the jester at once (`YellowBallTaken=Yes`), and he
    leaves the fifth clue (`CluesFound4=EWAN_FILM`).
20. The rope, used on the well, is tied on by Fred, and the well's
    rim then leads down into the mermaids' cavern
    (`ROOM_P21_Mermaids_Cavern`): a ruby on its floor
    (`OBJ_INV_RUBY`), and the way back up in the light's beam. From
    the well, the map leads anywhere in the maze. In the throne room,
    the ruby used on the throne turns it, with Scooby, into a secret
    passage (`ROOM_P19_Secret_Passage2`): stairs back up, and a tunnel
    blocked by a gargoyle's wall of fire (`GargoyleFlameActive`).
21. The fire goes out only once the room's share of Scooby Snacks
    has been eaten there: two at the easiest level (below), given to
    Shaggy (Scooby, clicked with the box, took none). The tunnel then
    leads to the treasury (`ROOM_P16_Treasury`), and the princess. Her
    scene gives the final clue, the "Pizza Palace Plans"
    (`FinalClue=Yes`), and the black knight comes; then the suspect
    board opens to be chosen from (`ROOM_Suspect_Chooser`).
22. The culprit is in the save from the start (`Whodunit`, this game
    `EWAN`); four of the five clues are named for him, and the one
    that isn't starts with `RH_`. A click on his picture played his
    unmasking (he'd made the dragon with the bellows, to have the
    castle for a pizza parlour), the princess's thanks, and the
    credits. The game then went back to the guest book, and the save
    file was gone.

At the hardest level, *Spooktacular* (`Difficulty=2`), the same route
was played to the end, Ewan again the culprit. What changed:

- Maria's trays have more dishes, plates among them; Ewan asks five
  questions, not three; Brad's armour has more pieces.
- The hedge maze has more ways back out to the garden: walking it to
  the centre meant skipping four of them, found one at a time.
- The magic mirror took four snacks before its toolbar closed, the
  level plus 2 (0x4168a8), as the save's `SnacksGiven=4` has it.
- The gargoyle's fire wanted four snacks, the level plus 2
  *(confirmed)*.
- Two of the five clues were red herrings (`RH_WIZARD_POTION`,
  `RH_BRAD_HELMET`), not one; the final clue and the ending were the
  same.

At the middle level, *Spookier* (`Difficulty=1`), it was played to
the end once more, Ewan again the culprit, with the crest's order 2,
3, 1, 4 and the skulls' combo 3, 0, 3, 2. Between the other two:

- Maria's trays had two plates, two bowls and four cups, so a plate,
  a bowl and two cups a side; Ewan asked four questions.
- The hedge maze had no way back out to the garden on the walk to the
  centre.
- The magic mirror took three snacks (the save's `SnacksGiven=3` in
  `ROOM_P07_Royal_Gallery`).
- The gargoyle's fire went out after three snacks, the level plus 2,
  and not before *(confirmed)*.
- Two of the five clues were red herrings, as at the hardest level,
  but not the same two: `RH_JESTER_TAP_SHOES` and `RH_WIZARD_POTION`,
  with `EWAN_BELLOWS`, `EWAN_COUPON` and `EWAN_K`.

A fourth game, at the easiest level, drew the jester (`Whodunit=JESTER`,
crest 4, 1, 2, 3, skulls 3, 1, 1, 0), and was played to the end with
the same route. The puzzles were as for Ewan at that level; what
changed was what the gang found:

- The clues are the jester's own, from the same places: a pizza coupon
  from Maria (`JESTER_COUPON`), a juggling book from Ewan
  (`JESTER_BOOK`), an "Applause" sign from Brad (`JESTER_SIGN`), a tin
  of makeup from the wizard (`JESTER_MAKEUP`), and, with the yellow
  ball, a red herring (`RH_MARIA_BOOK`). The final clue was the same
  "Pizza Palace Plans".
- The jester, accused, was unmasked in his own scenes (from
  `Treasury.720A_` to `E_`, the same names as Ewan's), then the
  credits, and the save was gone.
- Maria's trays had two plates and four bowls; Ewan asked three
  questions, as before; the mirror took two snacks, and the fire two.

A fifth game, at the easiest level, drew Brad (crest 2, 3, 1, 4,
skulls 1, 2, 1, 2), and was played to the end the same way. His clues:
a pizza coupon from Maria (`BRAD_COUPON`), an oil can from Ewan
(`BRAD_OIL`), an armoured glove from the wizard (`BRAD_GLOVE`) and a
coat of arms with the yellow ball (`BRAD_COAT`); from Brad himself,
the culprit, came the red herring (`RH_JESTER_CLOTH`). So the place
that gives the red herring isn't fixed, and can be the culprit's own.
Accused, he was unmasked in his own scenes, then the credits.

A sixth game, at the easiest level, drew the wizard (crest 3, 4, 1, 2,
skulls 0, 2, 3, 0). His clues: smoke bombs from Maria
(`WIZARD_SMOKEBOMBS`), a "Conjure Dragon" scroll from Ewan
(`WIZARD_SCROLL`), a pizza coupon from Brad (`WIZARD_COUPON`) and a
wand with the yellow ball (`WIZARD_WAND`); the wizard himself, the
culprit, gave the red herring, Brad's helmet (`RH_BRAD_HELMET`), as
Brad had in his game; in the jester's it came with the yellow ball.
Ewan's questions were new ones: what the jester is missing
(his juggling balls), what a T-shirt costs at the souvenir shop ($25)
and what the dining room serves (a cheeseburger). Accused, he was
unmasked in his own scenes, then the credits.

A seventh game, at the easiest level, drew Maria (crest 3, 4, 2, 1,
skulls 0, 0, 2, 2). Maria herself, the culprit, gave the red herring
(`RH_JESTER_CLOTH`), as Brad and the wizard had in theirs; her own
clues came from the others: a pizza coupon from Ewan (`MARIA_COUPON`),
keys from Brad (`MARIA_KEYS`), an "MH" licence plate from the wizard
(`MARIA_LICENSE`) and boots with the yellow ball (`MARIA_BOOTS`). Her
trays had a plate, three bowls and two cups. Ewan asked how many
the dining room seats (2), what the souvenir shop doesn't sell (anchovy sandwiches) and what a
water bottle costs there (4 tokens); a wrong answer ends his questions
without a clue, and they can be asked again. Accused, she was
unmasked in her own scenes, a sheriff among them, then the credits.

So each of the five has their own clues and ending, and the route
through the game is the same for all of them.

- **Maria's trays** (from the code): each dish is made with a colour
  (`G`, `R`, `Y`) and a kind, which gives its weight (0x427add): a cup
  (`C`) weighs 1, a bowl (`B`) 2 and a plate (`P`) 4, as the scroll
  says. A tray is a stack, and only its top dish can be taken
  (0x429270). A dish taken follows the pointer, and is let go with the
  pointer's speed (0x428340); it falls, and lands on a tray only if it
  was let go above that tray's top dish (0x427e71), so, with dishes on
  it, above the tray. Let go lower, it falls to the floor. The dishes
  are chosen at random: in two runs, two bowls and four cups, so a bowl
  and two cups a side. The longplay had a plate, three bowls and two
  cups *(confirmed)*.

- **The snack game** (from the code): knights come along three tables
  towards Shaggy, at the barrels. Shaggy walks up or down to whichever
  table is nearest the pointer's height, at most 10 px a frame; the
  pointer's x plays no part (0x419370). With the button held he fills a
  mug, and on its release slides it down the table. A knight that's
  reached by a mug drinks and slides the empty back; Shaggy catches it
  himself if he's standing idle at that table when it reaches the end
  (0x41a820). A full mug that passes the knights breaks off the far end
  (0x4188d0), and an empty not caught falls and breaks (0x418b85); each
  breakage costs one of the five mugs at the top (0x419e30), and the
  game ends with none. So: one mug per knight, poured as it comes on,
  then wait at that table. A knight that's drinking keeps coming on
  until the mug reaches him, and a second mug poured then goes past
  him. In the longplay, two mugs broke in about five minutes and the
  knights kept coming; the player left by the exit with 10 snacks
  *(confirmed)*.
- **Brad's armour** (from the code): each piece hangs on a spring
  from its place, and follows the pointer while the button is held on
  it (0x41dd60). The pieces come off in a set order (0x41f550): only
  the next one, pulled more than 60 px from its place, comes away and
  flies off (0x41de3e); the others spring back. Once the last is off,
  the puzzle is done (0x41f570) and `BradPuzzle=Yes` is saved.
  The order is the stack's, front first ([art.md](../formats/art.md#in-reluva)):
  pulled in Reluva at *Spookier*, the backmost piece and one out of
  turn sprang back, and the frontmost came away. Which
  pieces there are depends on how hard the game is (`EASY`, `MED`,
  `HARD` in the pieces' names, 0x41ea60).
- **The wizard's game** (from the code, and played): it keeps time
  to its music, at 1.3795 beats a second (0x41c679), in phrases of 16
  beats. Each phrase has a row of eight in a chart (0x46c5b0), one
  bottle for each beat or 6 for none: in the phrase's first eight
  beats the wizard lights those bottles on their beats, and in its
  last eight Scooby must click the same bottles on the same beats
  (0x41cd72). The bottles are numbered red 0, green 1, blue 2, pink
  3, yellow 4 and brown 5, by where the room keeps each (+0xf8 to
  +0x10c, filled by colour at 0x41cfe2 to 0x41d2a2) and the names
  spoken for them (0x41cf30); on screen, left to right, they're brown,
  blue, red, green, pink and yellow. The
  rows grow from three bottles to six. A phrase played right says
  "correct" and adds a Scooby Snack; one wrong breaks a glass, and
  after 5 less the level's mistakes (0x41c838), or when the music
  ends, the gang are back in the bedroom. Played by a script that
  read the beat off the stack at 0x41ceae and clicked mid-beat, it
  ran to the end of the music; the snacks went from 6 to 7.
  A snack isn't paid as a row is played: a row played right sets a
  flag (+0x11d, 0x41cd66), and the snack is paid at the next beat
  that has no bottle (0x41cac7), or as the next row is finished
  (0x41cc84), if no click has been wrong since (+0x11c). A wrong click
  sets that and breaks a glass (0x41ca2d), and is counted as a mistake
  as the next phrase begins (0x41c7ea). Played again by the same
  script, with each of these marked as it was reached: a snack at the
  first phrase's empty beats, so the flag starts set; the flag set
  again as the first row was played right; then a wrong click in each
  of the next five phrases. Again one snack, 7 to 8: none was lost,
  the script's clicks were judged wrong. It had the last three
  bottles in the wrong order, and every click on one of them was
  taken for a wrong one. With the order put right, it played every
  row right, no click was wrong, and a snack was paid for each row:
  13 of them, the snacks from 7 to 19 by the end of the music. In a
  longplay where the player lost the game, the original broke one
  glass a phrase, 11 to 12 s apart, and ended it as the fifth went,
  with no snack paid *(confirmed)*.
- **Snacks owed** (from the code): a room can want Scooby Snacks
  eaten in it before something opens. Each snack eaten counts
  (0x40b610, 0x40b68e, with `EAT_SNACK`) against the room's need
  (`+0x24`), which the secret passage sets to the level plus 2
  (0x416f30): two at the easiest level, three at the middle and four
  at the hardest, all played; clicked before then, its fire plays a hint scene
  (`Treasury.360A_`), and after, it goes out (0x416f03).
- **The culprit** (from the code): drawn when a game is begun, one of
  the five by `rand() % 5` (0x42e91b), and kept in the save as
  `Whodunit`. A new game at the hardest level drew Ewan again, with a
  new crest order (4, 2, 3, 1) and skull combo (1, 0, 1, 0).
- **The ending** (from the code, and played both ways): with the
  final clue found, a click on a suspect sets the board's flag if the
  name is the save's `Whodunit` (0x425d40), and the culprit's ending
  is one of `Treasury.720A_` to `E_` if it was, or `730A_` to `E_` if
  not (0x425eb0); then `ROOM_Credits`. So a wrong choice still
  unmasks the real culprit, with other scenes: with Brad chosen,
  Ewan was unmasked all the same, and taken away in handcuffs. Either
  way the game then goes back to the guest book, and the save is
  deleted. The longplay's culprit was the jester, unmasked in films of
  his own *(confirmed)*.
- **To the well** (from the code): the well in the maze
  (`ROOM_P22_Well_In_Maze`) is reached by the maze map's
  `OBJ_MAZEMAP_WELL` (0x42a9fb); no exit in the maze's own rooms leads
  there. The map (`OBJ_INV_MAZE_MAP`) is given by the wizard when the
  gang first come into `ROOM_P30_WFR` (0x42cd70), which is entered from
  the wizard's bedroom. The library's way to the bedroom
  (`OBJ_P25_TO_P24`) doesn't show at first, and the library's shelf
  wants the spell book (`OBJ_P25_WIZARDS_LIBRARY_SHELF`); Daphne takes
  the spell book in the princess's bedroom (0x415418). The well itself
  wants the rope (`OBJ_P22_WELL`).
- **The hedge maze** (from the code): a grid of cells, ten to a
  column, each a set of open sides: 1 back, 2 right, 4 ahead and 8
  left (0x42b744). The view never turns, so right is always the next
  column and ahead the next row (0x42c0f0, 0x42c200); where an exit
  leads out of the maze depends on the cell and how hard the game is
  (0x42c530). Its "ahead" pointer is hidden behind Shaggy, so it's
  found beside him.
- **The ghost** (from the code, and played): a click on any of a
  room's ordinary clickables has a chance in 30 of bringing the ghost
  (0x401504), in the rooms that place `OBJ_GHOST`: the souvenir
  shop, the gardener's house, the first arena, the storage room and
  the mermaids' cavern (0x40a990 does nothing elsewhere). It plays
  `Ghost_Appears`, and once it's done, the gang run from it down the
  1,920-pixel corridor of `ROOM_Ghost_Spot` (0x409c9c), then come out
  in the town. In Reluva, clicking a banner in the first arena every
  1.5 s, it came after 23 clicks, and the ghost, the chase and the
  town after matched the longplay's at 1,000 to 1,018 s at a median
  difference of 6 to 7 levels *(confirmed)*.
- **The cheat room** (from the code, and played): with `CheatRoom`
  on in `Scooby.ini` (`On`, `on`, `ON` or 1), F12 in any room
  (0x409cf1, through 0x4702c4's table of keys) goes to `ROOM_Cheat`,
  the street by night under a grid of fingerprints made in code
  (`OBJ_CHEAT_BUTTON`, 0x4046f8). Each is a room: pointed at, it
  shows the room's name below; clicked, it goes there. In Reluva,
  F12 from the first arena opened it, the second row's fifth
  fingerprint read `ROOM_P16_Treasury`, and a click went to the
  treasury *(confirmed)*. The name is drawn by Windows into a 1-bit
  bitmap 150 pixels high, and shrunk to its size by the program, which
  smooths it (0x444010). The font is asked for with no face, as bold as
  the System font and with its pitch and family, copied from its
  metrics (0x443e4e). Those say its pitch varies by a bit that, in a
  font asked for, means a fixed pitch, so the font mapper gives a
  fixed-pitch font over a sans serif one: Courier New Bold
  *(inferred)*. In Reluva it's that, or Liberation Mono Bold, made to
  its measurements, where the computer hasn't Courier New
  (`useSystemFonts`); the names came out so, in Liberation Mono
  *(confirmed)*.
- **Ewan's questions:** twelve, asked a few at a time and in no fixed
  order; the save's `[ROOM_Ewan]` keeps `CurrentQuestion` and which have
  been answered (`Question0` to `Question11`). A wrong answer is
  crossed out and the gang are sent away; the question stays the same
  when they come back. The answers seem to be in the names of Ewan's
  animations, `ANIM_EWAN_ANSWER` with the letter and the question's
  number counted from 1: B, B, A, D, B, A, B, A, C, A, A, B for
  questions 0 to 11 *(inferred)*: questions 2, 9 and 10 were answered
  so. In the longplay, questions 3, 5 and 11 were answered right with
  D, A and B, after wrong answers that sent the gang away; when they
  came back, the board was clean again *(confirmed)*.
- **The save** is written as the gang move between rooms: `[Game]`
  holds `StartRoom`, the clues and suspects, the films seen and the
  puzzles' state (some answers too, as `CrestSequence0`–`3` and
  `SkullCombo0`–`3`); each room has a section, with `OpeningPlayed`,
  `SnacksGiven` and its own state. A name from the save, picked in the
  Guest Book, and *Play* go straight to `StartRoom`, with no choice of
  how hard and no opening film.

- **Skipping** (from the code, and played): a film is skipped by
  Escape or Space, the input manager's keys 5 and 4, or by either of
  its buttons 0 and 1 (0x437245). Its keys are a table of Windows' key
  codes (0x4702c4, read by 0x43f840): Up, Down, Left, Right, Space,
  Escape, then F1 to F4. With the registry kept, Space skipped all
  three logo films. A film is skipped only when its room allows it
  (0x42ed30), which the room decides as the film starts (0x42ea90):
  - films 26 to 28, the three before the title, and film 0, only once
    `FBFTitleMovies` is `Yes` in the registry: the program writes it as
    the title is shown (0x426534), so on the first run they play
    through, and on later ones they can be skipped;
  - any other film once it has been seen, by the room's list of the
    films played (+0x10a), or always if `Scooby.ini` has
    `AbortMovies` on (`on`, `On`, `ON` or 1, 0x42eb79).
  The title is skipped to the Guest Book by Escape (0x4263b0), only
  once Escape has been up in the room (0x474d50, 0x40b8ae), so that
  one held down from a film doesn't skip it too. Run with the registry
  kept, Escape three seconds in reached the Guest Book by 7 s, not
  44 s; with `AbortMovies=On`, it skipped the opening film, and the
  drawbridge came 34 s in.
- **Settings and the registry** (from the code, and run):
  - It reads `[Settings]` from `Scooby.ini` in its own folder
    (`C:\Scooby.ini`, by 0x4408c0): `Debug`, `Window` (0x4361cf),
    `ArtDebug`, `BitmapHeapDebug`, `RendererDebug`, `ResourceDebug`,
    `ResourceHeapDebug` and `SoundStreamDebug`, all `off` or 0
    unless set; `CheatRoom` (0x408648) and `AltF4` (0x40af83), `Off`
    unless set; `MedievalStartRoom`, `ROOM_Title_Screen` unless set
    (0x42e80d); and `AbortMovies`. The CD has no such file, so each
    holds its default. It writes none: the code that would (0x409d70,
    0x409ed0) is never called.
  - It keeps what it remembers in the registry, under
    `HKEY_LOCAL_MACHINE\Software\TerraGlyph\Scooby` (0x4407e0 writes,
    0x4408f0 reads): `Sfx`, `Voice` and `Music`, the volumes, 0.95,
    1.00 and 0.90 unless set (0x408aa0), written from the options
    (0x421b4e); `FBFTitleMovies`, above; and `FBF`, `Yes` once the
    game is won, before the credits (0x426312), which it never reads.
  - It reads DirectX's version, `Software\Microsoft\DirectX`'s
    `Version`, only to log it (0x4409e2).
- **Input** (from the code, and played): the program asks whether a
  key is down by `GetAsyncKeyState` (0x43f840), by its place in a
  table of keys (0x4702c4): the arrows, Space, Escape, F1 to F12,
  Delete and the left button. Of those it asks for Escape, which skips
  a film or lines; Space, which skips a film too (0x43725e); F12, for
  the cheat room (below); Delete, which in the Guest Book takes out
  the chosen player and their save (0x422f3a); and in the films' loop,
  the arrows. Names are typed as characters (0x43f7b0). The mouse's
  buttons come from DirectInput (0x43f640), and either the left or the
  right is a click (0x43678e). In Reluva, a right click worked the
  menus as a left one does, and Delete took out a player and their
  save.
- **The pointer** is the program's own. It reads the mouse's motion
  from DirectInput (`GetDeviceState`, 0x43f4a0), raises it to a power
  (1.0, at 0x45f848), and adds it to where its input manager has the
  pointer (+0x144 and +0x148), held to the screen. It reads the buttons
  there too, as they are, once a frame. What's under the pointer is
  found only when the mouse moves: an exit's pointer (a pointing hand)
  shows, and a click on the exit is taken, only after a motion over it.
- **Its sound** is four streams, each a DirectSound buffer it asks to
  be told of as it plays (`IDirectSoundNotify`). Each stream's thread
  sleeps until it's given a sound (0x446860), then waits on a
  notification, a second of sound apart, and fills the second just
  played. A voice that can't be played this way is never finished, and
  the program waits for it: *Play* went no further than Shaggy's line
  until the notifications were stood in for. A stream ends once the end
  of its sound lies between where it last wrote and where play is
  (0x446c20). On a notification's offset exactly, the end is never
  between, and the voice never ends, so the program needs to wake a
  little after the offset is passed, as it would with a card.
  The streams are for the music and the voices, taken by whichever
  is free *(inferred)*: in a run from the title to the town, one
  stream's thread read the title's music, then Shaggy's line at
  *Play*, then the drawbridge's music, and another the Guest Book's
  music, then the bagpipes'. The effects are read only on the
  program's own thread, each sound at once, so they're never streamed.
  Which sound a read is of was found from where in its file it reads.
- **What's heard**, from a run recorded with `-wav`, from the logos to
  the opening film: sound throughout, but for 3.7 s between the logos.
  The voices and the music are the files' own samples, at their own
  speed: a second of the recording found in `VOICE.DAT` or `MUSIC.DAT`
  by cross-correlation matches at 0.94 to 0.99, the music's left and
  right at the same place, so not swapped. A 5¼ s line of Shaggy's,
  followed a quarter-second at a time, stays on the file's samples
  exactly, with no sample slipped or repeated as the stream refills its
  ring. The loudest moments, in the Guest Book, clip at most 9 samples
  in a second: those are the game's own levels *(inferred)*. Shaggy's
  line at *Play* is played at its full volume (found at 0.996 of the
  file's samples), and by itself reaches 30,417 of 32,767; the music
  under it, at 0.28, takes 18 samples of the second past the top. Reluva
  adds the buffers and saturates, as DirectSound's own mixer does, with
  the volume in hundredths of a decibel as it documents. The balance of
  voice and music is the original's: over the drawbridge's opening
  lines, the words stand 24.0 dB over the music between them in a
  longplay of the original, and 25.8 dB in Reluva, as near as the
  video's compression allows *(confirmed)*. The video can't show the
  clipping, its level being the recorder's. 25 s of the recording from the Guest Book, its music and
  voices, was listened to, and sounded right *(confirmed)*. What's said
  past the Guest Book, from a save at the drawbridge on into the town,
  was put through speech recognition, as were the lines the run read,
  each by itself: the same words, in the order the lines were read,
  Shaggy's at *Play* ("Like, groovy, hip, outta sight..."), then, in the
  town, Fred's, Daphne's and Velma's (`Town.110_1_FRED` to `_3_VELMA`)
  *(inferred)*. Whisper's small, medium and large models heard the
  same words in these lines, the drawbridge's and both films of the
  poem, but for "outta" or "out of", and a word in the poem that's
  "stand" or "Stan". Any line's words can be had the same way, from
  `VOICE.DAT` by `dat-sound` ([sounds.md](../formats/sounds.md)).
- **The music** (from the code, and played): most rooms share seven
  tracks, `Group1_1.Music` to `Group1_7.Music`, in turn. The program
  keeps a count for each of ten groups, each starting at
  `rand() % 3` (0x40872e), the random numbers seeded from the clock
  (0x40884e). A room of the group carries on with the track already
  playing, so going through several of its rooms changes nothing.
  Coming into one from a room with music of its own steps the count
  on and plays the next track from its start, or the first if there's
  no next (0x40aa74). Matched to the tracks by cross-correlation, the
  longplay steps through them so: 5, 6 and 7 at the start, then round
  to 1 and on, the count going on each time the gang come back from
  the town *(confirmed)*. In Reluva, from a save in the dining room,
  the dining room played `Group1_3` and the hall of doors went on with
  it; the town played the bagpipes, and the gardener's house
  `Group1_4`, from its start. Rooms with music of their own, as the
  longplay plays them *(confirmed)*:

  | Room | Track |
  |---|---|
  | Drawbridge | `Drawbridge` |
  | Town | `Bagpipes` |
  | The snack game | `Knights` |
  | The wizard's skull | `Skull_Puzzle` |
  | Hedge maze, the ghost's spot | `Hedge_Maze`, `Ghost_Spot` (the same recording) |
  | Below the balcony, the balcony, the princess's bedroom | `Princess_Bedroom` |
  | The suspects' board | `Track6` |
  | The wizard's game | `Wizards_Rule`, in `VOICE.DAT` |
  | Title, quit | `Title_Screen`, `Quit_Screen` (the same recording) |

- **The films** are played by Bink's own library. In Reluva, the
  opening film's pictures are the film's own as FFmpeg decodes it, but
  for the screen's 16 bits a pixel: within one level of the film
  rounded to 5-6-5, on average. They're shown at the film's 12 a
  second, each within 50 ms of its sound, timed on one clock. The
  sound is the film's own, at the film's level, the recording matching
  it at 0.94 to 0.99 throughout. The longplay shows 38 of the 56
  films, its frames matching the CD's, the opening film among them
  *(confirmed)*.

## In Reluva

### Loading and starting

- `binkw32.dll` is loaded first at its own address (0x20000), then
  `Scooby.exe` at 0x400000. The library's start-up runs, then the
  program from its entry point.
- The program believes it's in `C:\`: drive C: is the game's folder,
  where the program and `object.ini` are. What it writes goes to a save
  folder, if one is given; otherwise writing isn't allowed. A
  `Scooby.ini` put in the save folder is read as `C:\Scooby.ini`.
- **The registry:** what the program writes under
  `HKEY_LOCAL_MACHINE\Software\TerraGlyph\Scooby` is kept in the save
  folder's `registry.txt`, a `name=value` a line, and read back as the
  next run starts (`GameProcess::loadRegistry`), as a Windows that had
  run it would keep it. So the logos can be skipped from the second
  run on, as the program has it (0x426534 writes `FBFTitleMovies`,
  0x4408f0 reads it): played so, with the registry kept, in every run
  since. With no save folder it lasts only as long as the run.
- The import's `cd/` folder is drive D:. The drive is a CD (type 5),
  the only kind the program looks for its CD on (0x43ff7d). It finds
  `D:\Phantom.CD` there, and so reads `D:\Scooby\`
  ([game-files.md](game-files.md#finding-the-cd)).
- The program's threads each run on a host thread of their own
  (`Win32Process::useHostThreads`):
  - it makes four sound streams, each on a thread made suspended and
    then resumed (0x445fed), whose names come from its "SoundStream"
    settings;
  - Bink's library makes a thread for a film's sound.
- The screen is 640 by 480.
- **The pointer:** the program moves its pointer by the mouse's
  motion, from where it was, so the host's pointer is written into its
  input manager instead (`GameProcess::pointTo`), a pixel short, with a
  pixel's motion to bring it there, as it looks for what's under the
  pointer only when the mouse moves. The host's pointer is moved that
  pixel towards the screen's middle, so it never stops at an edge.
  That manager is found from the factory at 0x474d68, at +0xc, and
  checked by its vtable (0x45f808) before it's written. Before the
  manager is made, nothing is written.
- **The engine** runs the program on a thread of its own (`Player`),
  as Jinx's runs its own: frames are copied out as the program shows
  them, its sound is played through the mixer, and pausing suspends
  its threads. A button's or key's change is given to it once a frame,
  at most: given a press and its release in one frame, it would see
  only the release. A button's change waits a frame after the pointer
  moves, so the program has found what's under it first.

### In the launcher

- **The controls:** Game Controls lists the pointer's four directions,
  Click / Drag (the left button) and Skip Film (Escape), each with a
  controller's input too (`host/controls.cpp`). The program reads the
  mouse and keyboard itself, so the engine gives it the mouse's motion
  and button, and Escape, from whatever input they're bound to; any
  other key or button goes to it as it is, so a name can still be
  typed in the Guest Book, and the right button, Space, Delete and F12
  work as they do on Windows (see Input, above). The game has no
  controls menu of its own.
- **Continue Game, Pause/Break and the frame cap** aren't offered: the
  game picks a player's mystery in its own Guest Book, Pause/Break
  hasn't been tried, and the program paces itself. Leaving the window
  pauses it (the launcher's pause, as above).
- **Its saves** go to the launcher's save folder for the game, under
  `My Documents` as the program names it, so Backup and Restore takes
  them.

### Running it by hand

`reluva-tool terraglyph run <game folder>` runs the program headless,
on an import's folder. It says:

- what nothing stands in for;
- with `-log`, each stand-in called;
- with `-files`, each file opened, and at which frame;
- where a failure was, and the last stand-ins called.

Other options:

- `-shots <folder>` writes frames as TGA files, every 25th, or every
  `-every`'s;
- `-until <frame>` stops at a frame;
- `-key <frame>@<key>` and `-click <frame>@<x>,<y>` press a key or click
  at a frame, let go at the next;
- `-save <folder>` is where the program's writes go;
- `-limit` caps the instructions run; reaching the Guest Book's frames
  past 900 takes 30 to 60 billion;
- `-at <address>` prints the registers and the top of the stack each
  time the program gets there.

`reluva-tool terraglyph play <game folder>` runs the engine itself, in
real time, as a player would, with no window:

- `-for <seconds>` is how long, 60 unless said;
- `-click <second>@<x>,<y>` and `-key <second>@<key>` give input then:
  a key is `space`, `return`, `escape`, `delete`, an arrow (`up`,
  `down`, `left`, `right`), `f1` to `f12`, or a letter;
- `-shots <folder>` writes a frame a second;
- `-save <folder>` is where its saves go;
- `-every <ms>` writes a screen that often instead of each second, to
  follow a game played quickly, such as the snack game;
- `-wav <file>` writes the sound, as mixed, to a 16-bit stereo WAV
  file at 22,050 Hz, mixed by the real clock as a device would take it,
  with silence before the sound starts, so that its times are the
  screens' (the tool's clock, as the game's, is the real one);
- `-input <file>` follows a file as lines are added to it, for playing
  by hand while it runs: `click x,y`, `rclick x,y` (the right
  button), `down x,y` and `up x,y` (the
  button pressed and let go, for a drag), `move x,y`, `key name`,
  `log on`
  (each stand-in called, with its thread and where it was called from),
  `log some` (the same, less what every frame calls), `log off`,
  `threads`, `at <address> [register]` (the registers each time the
  program gets there, and the words a register points at; with
  `-trace`, which slows it), `at off` and `quit`. It's caught only
  where the interpreter starts a run of code: a jump's target or a
  call's return, a function called through a table, but not always one
  called directly, so a miss doesn't show the code wasn't run.

A puzzle that's set up at random, as the drawbridge's flags are, can't
be solved by clicks given beforehand: look at the frames and add lines.

Signing in as SCOOBY and choosing *Spooky*:

```bash
reluva-tool terraglyph play <game folder> -for 110 -save <folder> -shots <folder> -click 47@250,425 -click 48@105,390 -click 49@70,425 -click 50@70,425 -click 51@70,390 -click 52@475,425 -click 55@580,330 -click 75@100,420
```

## Sources and checks

- **Where the facts come from:** the two files' import tables, and the
  program running in the interpreter; the addresses, from `Scooby.exe`'s
  code.
- **How it was checked:**
  - `reluva-tool terraglyph run` on an import of the English GSP CD,
    looking at the frames it wrote;
  - `reluva-tool terraglyph play`, signing in and choosing *Spooky*,
    on to the opening film, and finding the save written; and with
    `-input`, the drawbridge's flags matched, a snack given to Shaggy,
    and the gang into the town, the castle's hall of doors, the
    armoury, the throne room and the dining room, with Maria's trays
    balanced; and a save from the throne room loaded in a new run; and
    from the dining room's save, the cheeseburger taken, two rounds of
    the snack game played (by a script that read the frames written
    every 100 ms and added lines to the input file), Ewan's questions
    answered and the storage room's shield and screwdriver taken; and,
    from the second arena's save, Brad's armour pulled off with
    `down`, `move` and `up` lines, and the shield given for the mirror;
    then the mirror put in the gallery's big mirror, and the gang through
    it and the four cameras' films watched; the jester's poem and the
    red ball; the gardener's crest, the hedge maze (by a script that
    tried each side's pointer and went depth first) to its centre and
    below the balcony, the tokens, the shears and the blue ball; the
    bottle, the grease, the armoury and the rope; the shears sharpened,
    the thorns cut, and the balcony, the library and the princess's
    bedroom; the spell book, the skulls, the wizard's game, the map,
    the well and the yellow ball; the rope, the ruby, the throne, the
    gargoyle's fire, the treasury, the final clue, Ewan accused, and
    the credits: the game played to its end;
  - against the original: a longplay of the English CD on Windows,
    from the opening film to the credits, published on YouTube (video
    `lOh_45DBjPo`), with its frames compared with Reluva's runs and
    rooms, its sound with Reluva's recordings, and the films it plays
    with the CD's;
  - for the questions answered since: the program's calls logged by
    `play`'s `-input` file (`log some`, and `at` for an address), with
    a stand-in's arguments printed by a change to the tool made for the
    run and not kept, the files and offsets read giving which sound
    each stream played; runs with the registry kept and with a
    `Scooby.ini`, and eight new games clicking the first flag; the
    three logo films decoded by FFmpeg, frame by frame, and every
    film's sound put through speech recognition (Whisper's small
    English model), as were the lines a run read and its recording;
    the poem's films and the lines quoted here again by its medium and
    large models;
    the recording's samples measured where they clip;
  - the stand-ins' unit tests, `common.unit.windows` and
    `common.unit.windows_more`
    ([windows.md](../../../common/x86/windows.md#sources-and-checks));
  - `terraglyph.unit.player`: a folder it can't run stops it, saying
    why; and what the program writes under its registry key is read
    back in the next run on the same save folder, and nothing is kept
    without one.

## Open questions

None now: what holds back the drawbridge's clicks is under step 7.

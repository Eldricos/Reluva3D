# Scooby-Doo! Jinx at the Sphinx: testing

## Automated checks

### Unit tests

`tests/engines/scoobydoo/unit/`, a file per topic, each a suite
`scoobydoo.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `scoobydoo.unit.controls` | The controls as bound: the mouse and Escape by default, the button and Escape from other keys with the mouse's button and Escape off, the pointer moved by a stick at its speed and clamped, a stick held at the start ignored, and everything let go on losing focus |
| `scoobydoo.unit.detection` | Recognising the game in a folder it runs from, by its files' names; not the program alone, nor the CD's root |
| `scoobydoo.unit.mmfw` | MMFW resource files built in the test: the header, the names and times, an entry's bytes, the checksum (and its value for `123456789`), and files that are refused; Verify Game Files on a game folder built of them, whole, with a file missing and with one damaged |
| `scoobydoo.unit.epac` | EPAC blocks built in the test, with made-up tables: long blocks against the transform written out the long way, the next block's overlap, an empty block's silence, mid and side, and blocks and tables that are refused |
| `scoobydoo.unit.films` | A film of two pixels built in the test: its whole frame, a change of one colour, its times shown and a time alone, and a track's sound placed at its frame's time; chunks, changes and tracks that are refused |
| `scoobydoo.unit.pictures` | Pictures built in the test: the packing undone, runs of see-through pixels and of a palette's colours, 4-byte pixels, rows padded to 4, and rows that run past their width |
| `scoobydoo.unit.animation` | An animation's parts played over time: a part's frames at their times, a loop back to its mark, a frame that holds, and the first frame that shows anything |
| `scoobydoo.unit.scripts` | A scripts file built in the test: its classes and entries, references, animations, the dig site's still, the scene played with a sequence run in it (its line, the speaker's lips and a film the steps wait for), and the data viewer's pages on it with pictures files built for it: the scene drawn and its sequence run, the pictures in turn, an entry's records |
| `scoobydoo.unit.content` | A mod profile's files on the program's two drives; the spoken sounds listed for subtitles, through a mod's sounds file, and lists that are refused; what the translation adapter says ([mods](systems/content.md), [translations](systems/translation.md)) |
| `scoobydoo.unit.import` | Importing from a copy of the CD, an install with the CD added, and the CD's image: which files go where, what the notes say, and when the import is incomplete; an install without the CD's files needing its disc |

### The basic engine test

`scoobydoo.engine` (`tests/engines/scoobydoo/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
With your own copy, imported (`tests/engines/scoobydoo/gamedata.cmake`,
ctest `scoobydoo.gamedata.<step>`, label `gamedata`): the game's folder
from `RELUVA_JINX`, or the launcher's entry for it. What the game saves
goes to the build's output folder, not the game's.

```sh
RELUVA_JINX=/path/to/Jinx ctest --test-dir build -L gamedata
```

| Step | What it runs |
|---|---|
| `release` | What the game is (`detect`) |
| `files` | The folder's files and their sizes, and every MMFW file's checksum (`files`, `mmfw-check`) |
| `pictures` | Every picture drawn (`mmp-check`) |
| `sounds` | Every sound decoded (`mma-check`) |
| `films` | Every film played through (`mmf-check`) |
| `scripts` | The script file's classes and every entry's records (`mms-classes`, `mms-dump`) |
| `scenes` | Three scenes' stills, and the town's first 3 s played, drawn from the scripts (`mms-scene`, `mms-scene-play`) |
| `viewer` | Each of the data viewer's pages, a few keys pressed (`page`) |
| `new_game` | `Scooby.exe` on a fixed clock from a new save folder: the logos, FRED signed in, Spooky, the opening film skipped, the statue taken, and the game quit from the Main Menu, as in steps 1 to 6 below; its pictures at set seconds, and its save, as checksums, and the save read (`play -fixed-clock 20000`, `save-dump`) |
| `load` | The same, then again on that save folder: FRED picked, the camp, and the van's toolbar with the statue in it (step 7) |
| `viewer_saves` | The `new_game` run, then the data viewer's Scenes page on its save folder: FRED picked on the Sign In screen, back in the camp, the van's toolbar with the statue in it; then VELMA made at *Spookier*, and her save read (`page -saves`, `save-dump`) |
| `content` | The game under mod profiles, as the launcher starts it, the program run each time (`content-check`): [mods](systems/content.md) |
| `translation` | A pack exported, again over itself, and checked (`translation-export`, `translation-check`): [translations](systems/translation.md) |
| `translation-play` | The new game's first 120 s with a pack whose every line is its sound's name: each line as it comes and goes, and shots at 83 s and 113 s with them drawn (`play -translation`) |

The records, in `tests/engines/scoobydoo/data/gamedata/english/`, hold
only checksums, counts and summary lines. The runs' clock follows the
instructions run, the threads take turns by them, and the date is
fixed ([systems/running.md](systems/running.md#playing-it)), so they
repeat exactly: two runs gave the same records. A change to the
pictures' colours failed `scenes` and `viewer`, and the pointer put a
pixel off failed `new_game`. If a change is meant, run again with
`RELUVA_GAMEDATA_UPDATE=1` and review the records' diff.

### What the automated checks don't cover

<!-- What only a person playing can check. -->
Running the game's own program, which the shared stand-ins' tests
(`common.unit.windows_more`, `common.unit.video`) cover only in part.
With an import of a complete CD,
`reluva-tool scoobydoo run <game folder> -shots <folder>` says how far it
gets and saves the frames it draws, and `reluva-tool scoobydoo play`
plays it as the engine does, with input at set times
([systems/running.md](systems/running.md#playing-it)).

The launcher's own checks of the game, in `gui.unit.library_maintenance`,
take its details, its icon, its name, its controls' group and its
reasons for what it doesn't offer. In the launcher's window, these are
yet to be checked by hand: adding the game and an install without its
CD, Locate Game, F12 screenshots, Backup and Restore of its saves, the
play statistics after a session, and the controls from a controller. The
library's entry, the details panel, Verify Game Files, Game Controls,
the controls rebound to keys and the window losing focus have been
tried (below).

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->

Each step with the `play` command's input for it, the seconds counted
from the start, as far as runs have gone. A run can be slower or faster
than these times, by several seconds on arriving somewhere: a click
before the scene is ready does nothing, so give each step room.

1. The logos, the title, and the Sign In screen (about 60 s).
2. A name typed and Play: `-type 65 FRED -click 70 575 265`. The
   difficulty screen comes up.
3. Spooky (Easy): `-click 85 105 440`. The opening film plays.
4. Escape skips the film: `-key 95 escape`. The camp is up by 105 s.
5. The green statue by the fallen stone: `-click 108 205 275`. It goes
   into the toolbar, and the Scooby Snacks count goes to 1.
6. Main Menu, Quit and Yes: `-click 120 55 445 -click 128 60 310 -click
   136 75 220`. The game ends, and the save is 315 bytes.
7. Started again with the same `-save` folder, the Sign In screen lists
   FRED. Pick it and Play: `-click 64 220 180 -click 68 575 265`. The
   camp comes up with no film and no statue on the ground. The van
   (`-click 82 55 445`) shows the toolbar with the statue in it.
8. From there, the tents: `-click 76 90 230`. A short scene plays, then
   the market with the *Papyrus Pizza* shop.
9. In the market, each from step 8 by itself:
   - the stairs (`-click 114 610 370`) lead back to the camp;
   - the pizza shop (`-click 114 230 350`): a scene with Velma, then
     the inside by about 160 s; its door (`-click 160 605 240`) leads
     back to the market;
   - the tent (`-click 114 520 250`): Fred and Daphne inside; the
     bottom edge (`-click 140 320 465`) leads back out;
   - the fruit stall (`-click 114 80 340`): the catching game by about
     150 s. Scooby follows the pointer (`-move 155 100 400 -move 159
     550 400`), and the jar at the top right (`-click 157 605 30`)
     leaves it.
10. Back in the camp, the Sphinx (`-click 78 600 215` after loading):
    Shaggy won't go, and the toolbar comes up for a Scooby Snack. The
    Snacks box, then Shaggy, then the Sphinx again (`-click 95 180 440
    -click 99 485 300 -click 103 600 215`): the gang goes to the Sphinx,
    by about 115 s.
11. At the Sphinx, each by itself: the left edge (`-click 125 25 300`)
    to its rear and the woman there; the right (`-click 125 620 250`) to
    the boat dock; the face (`-click 125 340 100`) for a line. Quit
    there and load again, and the game comes back at the Sphinx.
12. At the Sphinx's rear, Starry's mini computer: with `-commands`,
    page through the landmarks with the right arrow (536,240), then put
    each in its box, tallest at the left (the landmark at 314,190, then
    a box at 98 + 61 × its place from 0, 420), and press *Test Data*
    (80,355). Starry gives the patch, and the *Suspects and Clues* board
    shows it; its jar (605,445) goes back to the rear.
13. The fruit stall, played to its end, raises the Snacks, one for each
    fruit caught; it ends once the five crows on the ropes at the right
    have flown, about 100 s at *Spooky*. Then from the
    camp, the hut (328,175), the pyramid's doorway (520,300) and its
    entrance (210,280): two Snacks given to Shaggy and Scooby let the
    gang in.
14. Inside, the left door (90,220): the journal (565,380) goes into
    the toolbar. Back out (110,290), the torch (312,160), which burns
    only with the camp's statue in the toolbar: Daphne is gone. The right door (550,220): Helmut asks for the statue; given
    from the toolbar, he gives the UFO model, and a staircase opens.
15. The staircase (300,290): the chase, half a scarab in the toolbar,
    and a click on the scene that waits after (300,200) brings the gang
    back together in the corridor.
16. From there, the left door (90,220) and the journal given to Daphne
    from the toolbar: it's read aloud. Then the corridor's left edge
    (10,350) and the souvenir stall (280,220): Joseph, and the lamp on
    his counter (168,250) gives the flashlight.
17. In the rug tent, its back (190,220) leads to the rug game; won, it
    gives the star chart. Then the dock (from the Sphinx's front,
    600,300), the boat (480,300) and the pulley puzzle, solved: the
    rescue, the luggage tag, and the trip to the dig site.
18. At the dig site, the charcoal (605,350); back by boat (610,455);
    the napkin at Papyrus Pizza (540,392); in the servants' chamber
    (90,200), the charcoal from the toolbar used on the wall's map
    (38,260) gives the traced map.
19. At the dig site again, the map from the toolbar shows a cross; its
    flagstone clicked (165,240 in the run played) gives the stone. At
    the Sphinx's rear, the stone used on the wall (450,200) and the
    symbols pressed in the stone's order open the door.
20. At Papyrus Pizza, the prize machine (528,255): the coins in its
    slot (160,370), and *Stop* (310,318) as the light reaches the top
    left corner gives the scarab's other half, then the whole scarab.
21. The bottles (352,255): the tune played back, bottles 0, 1, 2, 1, 0
    from the left (55 to 575 across, at 230), gives the bumper sticker.
22. Snacks from the fruit stall; at the Sphinx's rear the Snacks from
    the toolbar (180,440) given to Shaggy (525,320) and Scooby
    (300,390), and the door (420,230). In the dark, the flashlight
    (505,440) on the dark (320,200); in the hidden chamber, the whole
    scarab (500,440) on the carving (315,145).
23. At the finale, Starry Skies (65,95): the unmasking, the credits, and
    the *Sign In* screen; quit from there.

Settings and saves, each from a save folder of its own:

24. `-ini Culprit=SUSPECT_JOSEPH`, then a new game (steps 2 and 3):
    `save-dump` on the save says the culprit is 3, `SUSPECT_JOSEPH`.
25. `-ini StartingScene=SCENE_SIGN_IN`: the Sign In screen by 10 s,
    with no logos.
26. From a loaded game, the van (55,445), Main Menu (45,435) and Sound
    (320,272); the Dialog slider dragged (`-drag 112 518 435 400
    435`); the jar (612,30) back to the Main Menu, then Quit and Yes
    (60,310 and 75,220). `save-dump` gives a dialog volume below 1,024.

At *Spookier*, from a save folder of its own, as steps 1 to 23 but for
these ([systems/running.md](systems/running.md#at-spookier)):

27. *Spookier* (285,440) on the difficulty screen. `save-dump` on the
    save gives level 1, and 3 Snacks needed for the pyramid and 3 for
    the Sphinx.
28. The mini computer: eight landmarks in feet, tallest first, in eight
    boxes; the pyramid's entrance takes three Snacks.
29. The rug game: sixteen rugs, four rows of four.
30. The pulley puzzle: four barrels, their counterweights the reverse
    of the script's set; every fish placed, Ishmael climbs out.
31. The Sphinx's door: four groups of symbols, pressed in the stone's
    order.
32. The prize machine: the light runs one way or the other; *Stop* as
    it reaches the top left corner gives the scarab's half.
33. The bottles: 0, 1, 2, 4, 1, 2, 0 from the left gives the fifth
    clue.
34. Three Snacks at the Sphinx's rear, then steps 22 and 23 with the
    culprit `save-dump` names; after the credits, the save is gone.

At *Spooktacular*, the same way
([systems/running.md](systems/running.md#at-spooktacular)):

35. *Spooktacular* (510,435) on the difficulty screen. `save-dump`
    gives level 2, and 4 Snacks needed for the pyramid and 4 for the
    Sphinx.
36. The rug game: twenty rugs, four rows of five. The pulley puzzle:
    five barrels.
37. The map: the flagstone dug up is picture object 23 + the marked
    flagstone `save-dump` gives.
38. The Sphinx's door: five groups of symbols. The bottles: 5, 4, 3, 2,
    1, 2, 3, 1, 4 from the left.
39. The prize machine: the light runs anticlockwise, fast; *Stop* as it
    reaches the top left corner gives the scarab's half.
40. Four Snacks at the Sphinx's rear, then the finale with the culprit
    `save-dump` names; after the credits, the save is gone.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English | Linux, `reluva-tool scoobydoo play` | The checklist above, by screenshots; the sound by a speech-to-text program |
| December 2026 | English | Linux, `reluva-tool scoobydoo play` | Steps 24 to 26, and `save-dump` on 140 saves made in runs |
| December 2026 | English | Linux, `reluva-tool scoobydoo play` | Steps 27 to 34: a game at *Spookier* to the end, by screenshots |
| December 2026 | English | Linux, `reluva-tool scoobydoo play` | Steps 35 to 40: a game at *Spooktacular* to the end, by screenshots |
| December 2026 | English | A published recording of the original at *Spookier* | The camp against Reluva's frame; the lines, by speech-to-text; steps 27 to 34's counts ([systems/running.md](systems/running.md#compared-with-a-recording)) |
| December 2026 | English | Linux, `reluva` on a virtual display (Xvfb) | The window's focus taken away and given back during the logos: the game held, dimmed, and went on from where it was ([systems/running.md](systems/running.md#in-reluva)) |
| December 2026 | English | Linux, `reluva` and the launcher on a virtual display (Xvfb) | Game Controls lists the six controls with their defaults. At Sign In, with Click / Drag bound to Space, the mouse's click on Quit did nothing, F was typed, and Space opened the *Quit?* screen; unbound, the click opened it |
| December 2026 | English | Linux, the launcher on a virtual display (Xvfb) | The library lists the game by its name with `Scooby.exe`'s icon (Scooby's head on its own white square); the details panel shows its record; More's Verify Game Files finds every file whole |
| December 2026 | English | Linux, `reluva-tool scoobydoo play -wav` | The sound, listened to by a person: the start, the opening film, the fruit stall, the bottle game and the Sound screen ([systems/running.md](systems/running.md#the-sound-listened-to)) |
| 29 December 2026 | English | Linux, `reluva-tool scoobydoo play -translation` | The content check; a made-up pack's subtitles seen on the difficulty screen and at the dig site, on time with the lines heard |

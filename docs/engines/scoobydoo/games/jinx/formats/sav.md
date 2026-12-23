# Scooby-Doo! Jinx at the Sphinx: saved games (`.sav`)

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/saves.cpp` · **Checked on:** the 140 saves made in runs, every one read, and fields changed on purpose in the game (December 2026) · **Confidence:** the layout from the code; what the fields hold confirmed or inferred, as marked

## Overview

Each player has one save, `<name>.sav`, in the save folder in My
Documents ([running.md](../systems/running.md#playing-it)). The program
makes it when the difficulty is chosen, and writes it again when the
game is quit (0x43cc70). Once the mystery's final clue is found, the
Suspects and Clues screen deletes it: with flag 72 set (tested at
0x45d3bd) it calls 0x43cdf0, which removes the player's file through
0x429fe0 and `DeleteFileA` (0x42a0c2) *(from the code)*; after the
*Spookier* and *Spooktacular* finales the save folder held no save
*(confirmed)*. It holds the game's state object, written by
its method at 0x4311f0 and read back by 0x430f60, then a list the
game's own part of that object adds (written at 0x401370, read at
0x401300). The file is little-endian.

## Layout

Each list is a 4-byte count, then that many values. On reading, the
program keeps at most the count given here; a longer list it would read
wrong, so Reluva refuses one.

| Size | Field |
|---|---|
| 4 | 6, the version: the program refuses any other (0x430f79) |
| 4 + 2 × *n* | The name, at most 10 letters ([The name](#the-name)) |
| 4 + *n* | The flags, 91 of them, a byte each ([The flags](#the-flags)) |
| 4 + 4 × *n* | The variables, 26 of them ([The variables](#the-variables)) |
| 4 + 4 × *n* | The toolbar's items, at most 4, by their numbers in the scripts, in the order given: the first is in the toolbar's first slot, the rightmost (0x401d20) *(from the code)* |
| 4 + *n* | The scenes seen, 52 bytes, one a scene ([The scenes seen](#the-scenes-seen)) |
| 4 + 4 × *n* | At most 5 values: nothing but the reader adds to this list (0x4311a8), so it is always empty *(from the code)* |
| 4 | `0xdeaddead`, or the program refuses the file (0x4311c9) |
| 4 + 4 × *n* | The Sphinx door's hieroglyphs, at most 5 ([The hieroglyphs](#the-hieroglyphs)) |

A new game's save is 303 bytes and 2 for each letter of the name (311
for `fred`, 309 for `bob`); each item in the toolbar adds 4.

### The name

Each letter is 2 bytes, numbered as the script's `theLetterMap` numbers
the Sign In screen's letters: *a* to *z* are 6 to 31, *0* to *9* 32 to
41, and a space 42. `fred` is 11 23 10 9 *(confirmed)*.

### The flags

Bytes of 0 or 1, set by number through 0x430e00 and read through
0x430e40. They are the scripts' flags, numbered the same: a sequence's
step 31 and 32 sets the flag by its number through that call (0x440d4d),
and a rule's 10 and 12 tests it (0x437853) *(from the code)*. Some are
set by the program's own code instead. Each was named from the scripts'
sequences and rules that set and test it, or from the code. The saves
fit those checked: flags 2, 3, 4, 5, 12, 13, 62, 63, 67 to 71, 73 to
77, 80 and 87 are set in the saves made after it happened, and not in
those before *(confirmed)*.

Many are first visits. A scene's script lists, as `SceneAndGameState`
records, the places it can be entered from or left for the first time,
each with a flag; on entering or leaving, the code (0x437af0, called at
0x43733d and 0x437ad0) sets that place's flag if it is clear, and
tells the code that picks the sequence to play (0x437bb0) whether it
was, which plays the place's first sequence the first time and one of
the others later
([scripts](../systems/scripts.md#coming-in-and-going-out)) *(from the code)*. A scene's first-arrival sequence is not picked
so: it goes by [the scenes seen](#the-scenes-seen). Flags 6 to 11, 15 to 23, 25 to 27, 29 to 35, 39, 43 to 46, 49,
51, 52, 54 to 58, 60, 61 and 64 are these; the table names those the
rules test for more.

Every flag but 0, 28, 53 and 90 is set somewhere. 0, 28 and 90 are
neither set nor tested. 53 is tested and never set, by the scripts or
the code ([below](#flag-53)) *(from the code)*.

| Flags | What they hold | Set by |
|---|---|---|
| 1 | The map traced in the servants' chamber | Its sequence |
| 2 | The Poinsettia Stone found | `theDigSiteSequenceFindPoinsettiaStone` |
| 3 | The charcoal picked up | `theDigSiteSequencePickUpCharcoal` |
| 4 | Daphne's diary read: the servants' chamber's diary film (`SCdiaryWithDaphne` or `SCdiaryWithoutDaphne`) seen; the chamber's rules for Daphne and the diary test it | A sequence's step 12, which both of the diary's sequences end with: it calls the scene's method at 0x402140, which sets it the first time (0x4021ae) |
| 5 | The Scooby Snack given in the camp | The camp's handler for a Snack given, 0x44dec0 ([the scripts](../systems/scripts.md#scooby-snacks)) |
| 12 | The statue given to Helmut in the King's Chamber | `theKingsChamberSequenceDaphneLostHelmutGetsGreenStatue` |
| 13 | Helmut's clue sequence played: on entering the King's Chamber with Daphne lost and flag 12 set, the code plays `...DaphneLostHelmutGivesClue` (sequence 96) once | `SceneKingsChamber`'s code (0x44e170) |
| 14 | Always as flag 12 once the statue is given: `...HelmutGetsGreenStatue` sets both, and only `...EnterFromSuspectClues` (sequence 87) clears it, which the chamber's rules play only when 14 is clear. So that rule and sequence 87 never play; the first entry after the Suspects and Clues board, where the statue's sequence goes, plays sequence 96 by flag 13 instead *(from the code)* | Those sequences, the three entry rules, and `SceneKingsChamber`'s code (0x44e0c9, 0x44e14a); no code reads it |
| 15 | The dig site left for the boat trip the first time | Its first-exit list |
| 16 | The King's Chamber entered from the pyramid with Daphne lost, the first time; all three entry rules want it | Its first-entrance list |
| 24 | The pyramid entered, its Snacks paid | Its sequences, one a level |
| 36, 37 | Daphne clicked in the servants' chamber, once and twice | Its sequences |
| 40, 86 | The flashlight just given, and taken | The souvenir stall's sequences |
| 41, 42, 47, 48 | Which of two lines comes next, for a hieroglyph clicked without the stone, the Sphinx tried without Snacks, and the half scarab tried at the hidden chamber *(inferred)* | Their sequences, one setting and one clearing |
| 50 | The Sphinx's inside lit by the flashlight | `theSphinxInteriorSequenceUseFlashlight` |
| 51 | The Sphinx's inside entered from its rear the first time; `theSIOnEnterInDarkness` wants it | Its first-entrance list |
| 53 | Tested by the Sphinx's inside, in the dark, to choose the first or second lines for the hidden chamber's exit; never set | Nothing ([below](#flag-53)) |
| 62 | The large map looked at | `theDigSiteSequenceViewLargeMap` |
| 63 | The Sphinx's door opened | The door puzzle's hieroglyphs (0x45c6ae); the rear's rules test it, `...Closed` for 0 and `...Open` for 1 |
| 66 | A clue found and not yet looked at | The code, 0x401a60; the Suspects and Clues screen clears it (0x45ddff) |
| 67 to 72 | The first to sixth clues found, the sixth the treasure's | The code that gives the next clue, 0x401a60 |
| 73 to 77 | The suspects met: Helmut, Starry, Ishmael, Joseph, the Turnbuckles | Their first meetings' sequences; the Suspects and Clues screen reads them (0x45d6ed) |
| 78 | Daphne lost in the pyramid | Set as she disappears, cleared at the chase's end |
| 79 | Started at a scene of `Scooby.ini`'s | The code, 0x40267c *(from the code)* |
| 80 to 83 | The prizes won at the prize machine: 80 the scarab, 81 the cheeseburger, 82 the sandburger or the sand statue, 83 the Scooby Snacks ([The prizes](#the-prizes)) | The prize machine, by the prize (0x457d02) |
| 84 | The scarab won and not yet given | The prize machine (0x457d4c); the pizzeria's sequence clears it |
| 85 | All four prizes won: while it is 0, the pizzeria's rule `thePPStartupIfNotFinishedRedemptionGameLogic` plays sequence 115, which hides picture object 12, the machine's *Out of Order* sign (`PZredemptionClosed`); with it set, the sign shows *(confirmed)* | The prize machine's last state (0x457e9d) |
| 87 | The statue picked up in the camp | `theGameCenterSequenceClickJadeUshabti` |
| 88 | The napkin taken | `thePizzeriaSequencePickUpNapkin` |
| 89 | A coin put in the prize machine | The code, 0x457972, which takes the coin (item 3) away |

The scripts test flag 71, the fifth clue, before the gang can go into
the Sphinx: the save made just after the door opened, with four clues,
doesn't have it.

#### The prizes

The prize machine builds its prizes from `theRedemptionGameScene`'s
record ([the scripts](../systems/scripts.md#the-prize-machine-and-the-bottle-game)), each with its flag, and leaves out one whose flag is set, so a
prize can be won once (0x4562b8 to 0x456745). The third place's prize is
the sandburger or the sand statue, by a random number each time the
machine is set up (0x4565dd). A prize whose place is 0, the Scooby
Snacks, adds six Snacks, at most 99; one whose place is 3, the scarab,
sets flag 84
(0x457d07 to 0x457d4c). With 80 to 83 all set, the machine goes to its
last state, which sets 85 (0x457da8, 0x457e70) *(from the code)*. The
saves made after the scarab was won have 80 set. Played on from one of
them, the other three won in turn gave 81 to 83 and 85, and six Snacks
*(confirmed)* ([what the prizes do](../systems/running.md#the-prizes-after-the-scarab)).

Flag 89 isn't cleared: the machine starts ready to play when it is set,
waiting for a coin when the gang has one, and idle otherwise (0x4574ed
to 0x457525). A miss and every prize but the scarab lead back to
playing again, so the one coin pays for every play *(from the code)*.

#### Flag 53

`theSIOnClickOnHiddenChamberExitInDarknessFirst` wants it 0 and plays
the hidden chamber exit's first lines in the dark (sequence 303),
`...Second` wants it 1 and plays the others (304). Neither sequence sets
it, no other sequence does, no first-visit list holds it, and the
program's code never passes 53 to the call that sets flags
(0x430e00), whose callers all give a number of their own or one from
the scripts. So the first lines play each time and 304 never does
*(from the code)*. Flag 52, the Sphinx's inside left for its rear the
first time, may have been meant *(guessed)*.

### The variables

Numbers of 4 bytes, set through 0x430e20 and read through 0x430e50.
Those matched so far:

| Number | What it holds | How it is known |
|---|---|---|
| 0 | The Scooby Snacks | 1 in a new game, as the toolbar shows (0x430d77), and 3 in the save made with three *(confirmed)*; one less for each given to Scooby or Shaggy (0x438260) *(from the code)* |
| 2 | Where it was saved, by the scenes' numbers ([below](#the-scenes-numbers)) | Each save came back in its scene *(confirmed)*. Each place the gang goes about in puts its own number there as it is made: the maker they share (0x4353c0) does so at 0x436c8c, for the places built on `MummyInteractionScene` (`SceneGeneric` and the five of their own) and the credits. The screens, menus and puzzles don't, so it holds the last of those places *(from the code)*. A new game has 12, the camp (0x4011a0) |
| 3 | The level: 0 *Spooky*, 1 *Spookier*, 2 *Spooktacular* | `StartingLevel` sets it (0x402729), and the mystery is set up by it (0x4013f5) *(from the code)* |
| 4 | The Music volume, 0 to 1,024 | 921 to start with (0x430d85) |
| 5 | The Dialog volume | 1,024 to start with (0x430d8f); dragging the Dialog slider made it 419 *(confirmed)* |
| 6 | The Sound Effects volume | 1,024 to start with (0x430d95) |
| 7 | The culprit: 0 Helmut, 1 Starry, 2 Ishmael, 3 Joseph, 4 the Turnbuckles | `Scooby.ini`'s `Culprit` sets it (0x401547), and two games made with Joseph named had 3 *(confirmed)* |
| 1 | Not used: nothing in the code or the scripts reads or sets it | Always 0 *(from the code)* |
| 8 | The suspect named at the finale, 5 for none | 5 in a new game (0x401552); set on the Suspects and Clues screen (0x45d43a), and the finale's rules compare it with variable 7 *(from the code)* |
| 9 to 13 | The five clues the mystery gives, by the clues' numbers | They matched the five clues a game gave *(confirmed)*. One of the five points to another suspect at *Spooky*, two at the other levels, the rest to the culprit, each drawn at random (0x401557 to 0x40177c, [the clues](../systems/scripts.md#clues-and-the-finale)) *(from the code)*: three games at *Spooky*, one each at *Spookier* and *Spooktacular* and a recording's at *Spookier* gave so *(confirmed)* |
| 14 | 8, the treasure's clue (`finalTreasureClue`) | Set with the five clues (0x401814) *(from the code)*, and in every save *(confirmed)* |
| 15 | The flagstone marked on the map, 0 to 3 ([The marked flagstone](#the-marked-flagstone)) | Drawn from 0 to 3 when the mystery is set up (0x401428) *(from the code)* |
| 16, 17 | Flagstones the level takes away, 5 for none: 3 and 4 at *Spooky*, 4 at *Spookier*, none at *Spooktacular* | Set by the level (0x401419, 0x401423); the dig site's state (0x44a830, 0x44a8b2) does something to picture object 23 + each, its flagstones: takes it away, by the name *(inferred)* |
| 18 | The Scooby Snacks still needed to go into the pyramid: 2, 3 or 4 by the level | Set by the level (0x401835); the pyramid's entrance takes them (0x4558e5), and its rules test it *(from the code)* |
| 19 | The Sphinx's tracks clicked, 0 to 2 | The Sphinx front's sequences *(from the code)* |
| 20 | The Scooby Snacks still needed to go into the Sphinx: 2, 3 or 4 by the level | Set by the level (0x40185e); the Sphinx's rear takes them (0x45d285) *(from the code)* |
| 21 to 24 | The bottle game, the mini computer, the boat's pulley puzzle and the rug game: 0 not won, 1 won, 2 its clue given | Each game sets 1 (0x454efb, 0x452de1, 0x448ba9, 0x459b08), and its scene's sequence 2 as the clue is given *(from the code)*. The saves have 2 for each game played *(confirmed)* |
| 25 | Where the camp's talk about the Scooby Snack has got to | The camp's sequences set 1 and 2 (0x44dcea reads it) *(inferred)* |

The culprit is chosen at random, 0 to 4, by the program's random
numbers (0x401531, 0x42b950), unless `Scooby.ini`
names one *(from the code)*.

#### The marked flagstone

Variable 15 is drawn from a shuffled bag (0x42ba60, 0x42bab0) that the
call at 0x401428 fills with 0, 1, 2 and 3: four numbers, not five
(0x42bb80). A number equal to variable 16 or 17, a flagstone the level
takes away, is drawn again, up to twice; a bag gives no number twice
until it is empty, so the second draw is always kept *(from the code)*.

The Map screen shows one of `theMapScene`'s five large maps by it
(0x44a346), and at the dig site a click on picture object 23 + *n*
finds the stone when variable 15 is *n* (sequence 38), and misses
otherwise (39 to 41, at random) (0x44a96f) *(from the code)*:

| Number | Map | The cross | Picture object |
|---|---|---|---|
| 0 | `MapTrace_02` | At the back, left of the obelisk | 23, at 128, 218 |
| 1 | `MapTrace_04` | At the front, on the left | 24, at 107, 268 |
| 2 | `MapTrace_01` | At the front, on the right | 25, at 412, 257 |
| 3 | `MapTrace_03` | At the back, right of the obelisk | 26, at 277, 233 |
| 4 | `MapTrace_05` | At the back, on the right | 27, at 417, 221 |

The crosses are as the maps are drawn *(confirmed)*. 0 and 2 were dug
up where the table says, in our games *(confirmed)*; 1 was drawn in
three games that didn't reach the dig site; 3 was the map a recording's
game at *Spookier* showed *(confirmed)*. 4 is never drawn, and its map
and flagstone never marked: at *Spooky* 3 is drawn again, so only 0, 1
and 2 are marked, which the saves bear out: those made at *Spooky* in
our runs hold 0, 1 and 2, and never 3 or 4 *(confirmed)*.

### The scenes seen

A byte a scene, by its number: 1 once the player has been there
*(inferred)*. On entering a scene not yet seen, the game plays its
first-arrival sequence, if it has one ([kind 6](../systems/scripts.md#the-application-and-its-scenes))
(0x437230, 0x430f50 reads the byte) *(from the code)*. A place the gang
goes about in sets its byte as it is left, as the place is taken down
(0x436d60, 0x430f30 at 0x436d9f); the puzzles set theirs themselves
(0x448035, 0x451786, 0x4544de, 0x456288, 0x458b6d, 0x45b7f2), and the
fruit stall doesn't *(from the code)*. The bottle game reads and sets its own, 25, for
its first visit's line (0x4544bf) *(from the code)*. A new game's first save has none set; by the market's,
the camp (12), the town (21), the Sphinx's front (34) and rear (33) and
the mini computer (37) are. Scenes the game never puts the player in,
such as the Sign In screen, are never set.

### The hieroglyphs

The script entries of the hieroglyphs placed in the Sphinx door's
puzzle *(seen, not traced)*. The save made as the door opened at
*Spooky* holds three, `sdpHieroglyphSpooky01`, `06` and `09`; the later
ones hold the same three and -1 twice, and the others five -1s. At
*Spookier* the door's save holds four, `sdpHieroglyphSpookier05`, `07`,
`08` and `04`, and -1 once; at *Spooktacular* five,
`sdpHieroglyphSpooktacular07`, `10`, `08`, `01` and `02`
*(confirmed)*.

### The scenes' numbers

The program's names for them, which `Scooby.ini`'s `StartingScene`
takes (the table at 0x4a23f0), by number:

| Numbers | Scenes |
|---|---|
| 0 to 11 | `SCENE_STARTUP`, `SCENE_SPLASH_SCREENS`, `SCENE_TITLE_SCREEN`, `SCENE_LEVEL`, `SCENE_QUIT`, `SCENE_SIGN_IN`, `SCENE_FINALE`, `SCENE_CREDITS`, `SCENE_MAIN_MENU`, `SCENE_SOUND_OPTIONS`, `SCENE_SUSPECT_AND_CLUES`, `SCENE_DIARY` |
| 12 to 21 | `SCENE_GAME_CENTER` (the camp), `SCENE_SOUVENIR_SHOP`, `SCENE_PYRAMID_CENTER`, `SCENE_PYRAMID_ENTRANCE`, `SCENE_PYRAMID_INTERIOR`, `SCENE_PYRAMID_CHASE`, `SCENE_SERVANTS_CHAMBER`, `SCENE_FOOD_FIGHT`, `SCENE_KINGS_CHAMBER`, `SCENE_TOWN` (the market) |
| 22 to 29 | `SCENE_RUG_BOOTH`, `SCENE_RUG_BOOTH_GAME`, `SCENE_PIZZERIA`, `SCENE_PIZZERIA_FOUNTAIN`, `SCENE_REDEMPTION_GAME`, `SCENE_BOAT_TRIP`, `SCENE_BOAT_DOCK`, `SCENE_BOAT_PUZZLE` |
| 31 to 38 | `SCENE_DIG_SITE`, `SCENE_SPHINX_DOOR_PUZZLE`, `SCENE_SPHINX_REAR`, `SCENE_SPHINX_FRONT`, `SCENE_SPHINX_INTERIOR`, `SCENE_SPHINX_HIDDEN_CHAMBER`, `SCENE_MINI_COMPUTER_GAME`, `SCENE_MAP` |
| 39 to 51 | The demo's scenes, then `SCENE_EXIT_GAME` (50) and `SCENE_BRAND` (51) |

30 has no name.

## In Reluva

- `src/engines/scoobydoo/formats/saves.cpp` (`readSavedGame`) reads a
  save, checking its version, counts and end mark, and names its
  scenes, suspects and levels. `writeSavedGame` writes one, refusing a
  name or a list the program wouldn't read back, and `newSavedGame`
  gives a new player's.
  `reluva-tool scoobydoo save-dump <file.sav>` shows one.
- `src/engines/scoobydoo/game/progress.cpp` turns the viewer's player's
  state into a save and back, and lists the players saved, in the save
  folder the hosted game writes to, so that either can play on from
  the other's: the viewer loaded FRED's save from the hosted game's
  run, and the hosted game listed and loaded a player the viewer had
  made, in the camp *(confirmed)*. Of the 376 saves made in runs, each loaded and saved
  again gives the same bytes but three: those written just after the
  Sphinx door, which hold only the groups drawn, three at *Spooky*.
  Reluva writes five, the rest -1, as the game's own saves hold once
  loaded again; the program reads both the same.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s writer and reader of the
  state, the code that sets up a new mystery (0x4013e0) and reads
  `Scooby.ini`, at the addresses given, read with `reluva-tool
  pe-disasm`; every call that sets a flag, and every sequence step and
  first-visit list in the scripts that does, from `mms-dump`; the five
  maps drawn by `mmp-picture`; saves made in runs, compared before and
  after a change made in the game.
- **How it was checked:** every save made in runs read by `save-dump`;
  `scoobydoo.unit.saves` on bytes built in the test.

## Open questions

None: every flag is accounted for in [the flags](#the-flags).

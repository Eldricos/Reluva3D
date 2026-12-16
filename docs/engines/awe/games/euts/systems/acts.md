# Evil Under the Sun: acts

> **Status:** partial · **Code:** `src/engines/awe/game/story.cpp` (shared, `GameFlow::countedCompletion`), `src/engines/awe/game/scene_page.cpp` (`GameFlow::loadingByAct`), `src/engines/awe/euts/script.cpp` (`eventsleft`), `src/engines/awe/euts/euts.cpp` · **Checked against:** the code (`euts.exe` against `motoe.exe`); every act started with `awe game-run` · **Confidence:** from the code

## Overview

Orient Express's acts ([../../motoe/systems/acts.md](../../motoe/systems/acts.md)):
`text\acts.txt`, a row an act, its PreLoad, location and Post Load
scripts run in turn. Evil Under the Sun's acts have a number and no
letter, its table other columns, and an act ends by itself once its
conditions all hold, where Orient Express's runs an Event that names
the next.

## How it works

**Names.** An act's name is read as the number in its first two
characters, its letter always 1 (`0x43f4d0`, `0x43f510`): `2` is act 2,
and `01A`, `01B` and `01C` are all act 1. The loader takes the first row
whose act is the one on (`0x423f60`), so `01B` and `01C`, the
developers' (`poirot.flat_KRISTEST`, `hotel.lobby_entryway01`), are
never loaded. The `act` condition reads names so too.

**Columns** (`0x423e50`): Act, PreLoad, Location to Load, Post Load,
Time of Day (`night` anywhere: night), Weather (`snow`, `blizzard`),
Music (played from `sound\music\`, "0" none), then three Completion
Conditions. No Train Moving and no Event.

**The end of an act** (`0x40a82d`). Each time the main runner's queue
runs dry, the three cells that aren't "0" are joined by `", "` and cut
at each comma; every clause, its leading spaces off, is tested alone,
and the count of those that don't hold is the conditions left
(`0x4251f0`; -1 for an act with none, act 8). At 0 the game runs
`act <its number + 1>` ("act %02d"). Act 4 has one more step of its
own, in the code: while `act 4, !tag act4b` holds and so do
`talk 4lmrl f, talk 4crhl b, talk 4asbb b, tag barryenginedone,
tag chemistryset`, it runs `tag act4b` (`0x40a89a`).

**Hints.** The game keeps the fewest conditions left so far
(`[0x499c68]`): set when the act loads (`0x4241a1`), and each time the
count falls below it, the tag `acthintcount` is removed (`0x413430`).
Poirot's flat counts the hints asked for since with
`tag acthintcount +1, talk com_flatfinger 2` (`0x40f427`).

**`eventsleft n`** (`0x408ba3`), a condition: the conditions left equal
to n, or less or more with `<` or `>`. The number is read from the whole
word, so it's 0 after a `<` or `>`; the one use is `eventsleft 1`
(`Hotel.Upstairs_Hallway05_05`).

**Visits** (`0x409431`). Entering a scene adds the act to the text tag
named after its file, as in Orient Express (`0x437452`). The act is its
number alone, two digits with no letter (`%02d`, `0x43f520`): a save the
game made in act 1 holds `01`. But
`beenthere <scene>` doesn't add `.ac3` and compare whole names: it joins
the acts of every text tag whose name holds `<scene>`, ignoring case
(`0x4137d0`, matched by `wcsstr` at `0x43fb40`). The act, or `ever`, is
then looked for in that list. So a visit to an act's variant counts for
the scene's plain name. George is on the beach in act 5 only once
`beenthere ext.tennis_court01` holds, and in act 5 that court is
`Ext.Tennis_Court01_05`.

**The start** is Orient Express's (`0x4026d2`): `musica motoetheme,
movie logos inscene`, then `scene menu.main_01 1 0`. The main menu's
Play is the hotspot `playgameover` (`act`); its nine `playover` spots
are the developers' (`debug`): a walk test, a close-up test, and acts
2 to 8.

**The loading screen** (`0x4235e0`) is shown only for an act's location
(state 1) or a saved game's (7), not for a walk into another place
(5): `interface\loading\loading_act%d.jpg` by the act's number, else
`loading_generic.jpg`, with `wheels%02d.png`'s seven frames turning
(`0x423dd0`), 5 pixels left of the middle at y 550, as Orient
Express's. The release has only `loading_generic.jpg`: no act pictures
and no wheels.

## In Reluva

- `readActs` with `GameFlow::countedCompletion` reads the columns so and
  keeps an act's first row; `parseActName` without letters reads the
  names (`GameFlow::actLetters`).
- `Story::conditionsLeft` counts them as the game does; the runner's
  queue running dry starts the next act, or `GameFlow::actStep`'s
  script. `acthintcount` goes as the game's does.
- `GameFlow::loadingByAct`: the loading screen for acts and saved games
  only, by the act's picture.
- `GameFlow::visitsByPart` makes `beenthere` take every visit tag whose
  name holds the scene's.
- `GameFlow::newGame` is `playgameover`, for the tools that start a
  game by the mouse.

## Sources and checks

- The code at the addresses above, against `motoe.exe`'s acts.
- `tests/engines/awe/unit/euts.cpp` ("acts"): a table made in the test,
  its rows, the conditions counted, the next act started, act 2 never
  over. "visits": a variant's visit counts for its plain name, and not
  in Orient Express.
- `reluva-tool awe game-run <game>`: all eight acts start, and run their
  scripts to the end; `-solve` starts a new game by the main menu's
  Play and walks about Poirot's flat.

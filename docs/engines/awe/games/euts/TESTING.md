# Evil Under the Sun: testing

The game is recognised and its files read, but not played yet
([PLAN.md](PLAN.md)); each phase adds its tests here.

## Automated checks

### Unit tests

- **`awe.unit.attwn`** (detection): made-up files are recognised as this
  game, not playable, with Granny 2.7's arithmetic and the 1024×768
  frame.
- **`awe.unit.formats`** (`ac3`): an `.ac3` scene made in the test,
  its long scripts and new fields, read whole, and by its file's name.
- **`awe.unit.formats`**: Granny 2.7's magic, `D4Constant32f`, the
  `D3I1` formats, identity curves with no dimension, the quaternions'
  sum rounded as 2.7 does it (values where it differs from 2.6's), a
  curve played on past its last knot.
- **`awe.unit.euts`**: where its rules differ from Orient Express's, on
  tables and states made in the test: the dialogue tables without an
  Act column, the manager's two players, goodbyes and `interrupt`, the
  act 8 finale, the speakers' colours (movie subtitles too), the `talk`
  and act conditions, the night lights, the saves' act row, `shuffle`.
- **`awe.unit.characters`**: the gesture and talking idle eases, and the
  layers over the body summed over fifteen slots, against Orient
  Express's.

### The basic engine test

Not yet in `awe.engine`.

### The game-files test: with your own copy of the game

As Orient Express's ([../motoe/TESTING.md](../motoe/TESTING.md)), from
the same script (`tests/engines/awe/gamedata.cmake`), with `RELUVA_EUTS`
naming the folder that holds `euts.exe`:

    RELUVA_EUTS=/path/to/euts ctest --test-dir build -R awe.euts.gamedata

| Step | What it runs |
|---|---|
| `awe.euts.gamedata.release` | What the game is (`detect`) |
| `awe.euts.gamedata.files` | Every file read (`awe files-check`) |
| `awe.euts.gamedata.scripts` | Every script's commands counted, and the verbs Reluva doesn't know (`awe script-check`) |
| `awe.euts.gamedata.route-search` | A way from a new game to the credits, searched for once (`awe game-run -solve -mouse -characters`): 1,639 actions, in about 75 minutes |
| `awe.euts.gamedata.route` | The whole game by it, four ways (`awe game-check -quick`): by the mouse with sound, by the hand alone, saved and loaded after every action, and wandering off it |
| `awe.euts.gamedata.import` | The game imported from its three CDs (`import`, with `RELUVA_EUTS_CDS` naming a folder that holds them, each in a folder of its own), each file compared with the installed game's; skipped without it |

The records are in `tests/engines/awe/data/gamedata/euts-english/`. As
Orient Express's, the route is kept in the build
(`gamedata/awe.euts/route.txt`), as it names the game's files; the record
holds its checksum. It is searched for by the mouse alone, so every
click and use is where the game's pick finds it. Played with sound, the
last click of act 7 takes about 18 minutes of game time: the cave scene
and act 8's summation, as long as in a longplay of the original.

### Against a longplay of the original

A longplay of the English release, one file per act (a prologue, acts
1 to 7, an epilogue; 960 by 720), was set against the route.

- **The movies.** Every movie was fingerprinted with `ffmpeg`, two frames
  a second at 16 by 12 in grey, and so was the footage. Each movie was
  then found where its frames correlate best. 52 of the 54 movies are in
  the footage, almost all scoring 0.95 to 1.00. The route plays every one
  of them, in the same acts. Four aren't in the footage, and the route
  doesn't play them either: `thesuspects` and `thechasecontinues` (only the
  main menu's gallery has them), `emilyrows` and `establishingshot01`
  (nothing plays them). The order inside an act differs only where the
  player chooses the order.
  - Where the counts differ, the route did something optional the
    player didn't: darts in act 2 (`dartboard`, a general comment), and
    the tower's binoculars again in act 6 (`periscope01`, `Hotel.Tower_02`).
  - Where they agree: `bathtub` twice in act 2, and `poirottests` seven times
    running in act 5.
- **The clock.** `-play -times` gives the game's clock at every action,
  the skipped movies counted at their length. With sound, the player has
  the flat at 9:36 after the logos (the notebook opened at 9:41), where
  the footage opens the book at 9:40. Each act takes the route 1.4 to 2
  times as long as the footage: the search goes everywhere a player
  needn't.

### What the automated checks don't cover

What the game-files steps don't run, with your copy by hand, as phase 1
did:

    reluva-tool awe files-check <game> -gr2 -curves -textures
    reluva-tool awe files-check <game> -oodle
    reluva-tool awe files-check <game> -bik
    reluva-tool awe files-check <game> -sound
    reluva-tool awe files-check <game> -text
    reluva-tool awe files-check <game> -ac2
    reluva-tool awe script-check <game>
    reluva-tool awe path-check <game> -all
    reluva-tool awe bink-check <game> <movie.bik>... -frames 12
    reluva-tool import <first CD> <dest> -patch <second CD> -patch <third CD>

The results phase 1 had are in [PLAN.md](PLAN.md#phases).

## A playthrough by hand

Not yet possible.

## Last checked

14 December 2026: the route steps on the English release, Linux. The
search found the same route as a search run apart from the test; the
route played the four ways, each to the credits.

13 December 2026: the commands above, on the English release, Linux;
`bink-check` over all 85 movies' first 12 frames, every pixel the same
as `binkw32.dll` 1.8s's.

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

### The game-files test

None yet: phase 5 adds the `awe.euts.gamedata` steps.

### What the automated checks don't cover

The game's own files: until phase 5's steps, check them with your copy
by hand, as phase 1 did:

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

13 December 2026: the commands above, on the English release, Linux;
`bink-check` over all 85 movies' first 12 frames, every pixel the same
as `binkw32.dll` 1.8s's.

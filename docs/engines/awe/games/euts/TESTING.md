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
    reluva-tool import <first CD> <dest> -patch <second CD> -patch <third CD>

The results phase 1 had are in [PLAN.md](PLAN.md#phases).

## A playthrough by hand

Not yet possible.

## Last checked

12 December 2026: the commands above, on the English release, Linux.

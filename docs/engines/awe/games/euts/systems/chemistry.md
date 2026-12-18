# Evil Under the Sun: the chemist's tests

> **Status:** done · **Code:** `src/engines/awe/euts/puzzles.cpp`, `src/engines/awe/euts/puzzles.h`, `src/engines/awe/game/scene_cursor.cpp` (the tube in hand) · **Checked against:** the code (`euts.exe`); the bench in act 5 drawn with `awe page-shot` · **Confidence:** from the code unless marked

## Overview

The chemist's back room (`Leather.Chemist_Set.ac3`, `PUZZ "chemistry"`) is a
bench with a microscope, a book, *The Chemist's Friend*, and a rack of ten
test tubes. A test goes like this:
1. The player uses a sample on the rack, which fills its tube.
2. The player takes the filled tube.
3. With the book open, the player clicks the chapter where the substance
   belongs.

The right chapter brings Poirot's test movie and his verdict. A wrong one
puts the tube back.

Almost all of it is the scene's own scripts. The puzzle class (`0x407610`,
vtable `0x4835dc`, 12 bytes) keeps the tube in hand. It draws that tube by
the cursor and answers two words, `tube` and `chapter`. It has no update,
no drawing of its own in the scene and no mouse handling.

## How it works

### The scene's part

- **Filling a tube.** Using a sample on the rack (the rack's `listB`)
  runs `sounda addtotube, tag chemtestNN +1, update`. The samples are:

  | Tube | Item | Right chapter |
  |---|---|---|
  | 1 | `packet` | 3, Drugs |
  | 2 | `bottlesuntan` | 2, Cosmetics |
  | 3 | `stickpin` | 5, Oils and Waxes |
  | 4 | `flask` | 3, Drugs |
  | 5 | `chickenfeathers` | 1, Blood |
  | 6 | `bottlesmashed` | 2, Cosmetics |
  | 7 | `tablets` | 3, Drugs |
  | 8 | `bottlegrenadineempty` | 4, Foodstuffs |
  | 9 | `bottleunmarked` | 2, Cosmetics |
  | 10 | `oilyspot` | 5, Oils and Waxes |

  - The item is used up. The grenadine bottle is the exception: its script
    restores it, and its own `!tag chemtest08` stops a second fill.
  - The chapters are the table at `0x48ce12`.
- **What `chemtestNN` means:**
  - unset: the empty tube (`tubeNN.png`, `!tag chemtestNN`);
  - 1: filled (`tubeNN_full.png`, and the tube's hotspot);
  - 2: tested. Neither picture shows, so the tube is gone from the rack.
- **The book.** Clicking the book opens it: `tag chemistfriendopen` shows
  `bookopen.jpg`. The five chapters' hotspots are on its contents page.
  Leaving the scene closes it.
- **The microscope.** It isn't the puzzle's. Hair under it sets `tag
  hairtest +1`, and the second sample shows `Leather.Chemist_Hair`.
- **The way in.** From the chemist's shop, once `tag chemistryset` is set
  (line `4AHPO b`, act 4). Before that, `talk com_po 7` runs.

### The puzzle's part

**The condition `action <word>`** (`0x407910`):
- `tube` holds with no tube in hand;
- `chapter` holds with a tube in hand and no item in hand;
- every other word is false.

The tubes' and chapters' hotspots name these conditions in their `listB`,
so a click that doesn't fit runs nothing.

**`action tube <n>`** (`0x407740`) takes tube n:
- it hides the scene's `tube<nn>_full` object;
- it plays `testtube1` or `testtube2`, picked by rand() & 1.

A scene `update` shows the tube again by its condition, so the puzzle hides
it again after each one (`0x4079d0`).

**`action chapter <m>`** (`0x407801`) with tube n in hand puts the tube
down. Then:
- **Wrong chapter:** `tube<nn>_full` shows again and `talk gen_tests 2`
  runs ("not in that chapter"). There's no limit on tries.
- **Right chapter:** this runs:

  ```
  tag chemtest<nn> +1, fade out, update, movie poirottests inscene, fade in, talk gen_tests <n+2>
  ```

  Then one more tag is added by the tube:

  | Tubes | Tag added |
  |---|---|
  | 1 | `, tag act6chemtest +1` |
  | 5, 8, 10 | none |
  | 2, 3, 4, 6, 7, 9 | `, tag act5chemtest +1` |

  Act 5's goals need `act5chemtest 6` and `hairtest 2`; act 6's need
  `act6chemtest`.

**The tube in hand** (`0x407980`, from the cursor's drawing `0x4186d2`):
`curtesttube.png` is drawn at the mouse plus (31,31), held in 62 pixels
from the right and the bottom, like an item in hand. It shows only when
the plain arrow would:
- with an item in hand, the item's cursor is drawn instead;
- over a hotspot with its own cursor (the tubes, the chapters, the exit),
  that cursor is drawn instead.

The tube in hand isn't kept. A new puzzle is made on each visit, so a tube
taken out of the scene is back on the rack next time.

### Sounds

| Sound | When | By |
|---|---|---|
| `testtube1` or `testtube2` | A tube taken | The puzzle |
| `addtotube` | A sample put in | The rack's script |
| `bookopen` | The book opened | The book's script |
| `microscope` | A hair looked at | The microscope's script |

## In Reluva

- `euts::ChemistrySet` keeps the tube in hand. ScenePage's puzzle hooks
  answer the words (`chemistryCondition`, `chemistryAction`).
- The "update" verb hides the tube in hand again.
- `drawCursor` draws the tube.
- rand() is `ScenePage::puzzleRand`, as for the other puzzles.
- For the route search the bench is a puzzle (`puzzleStep`): it opens
  the book, takes the first filled tube (`chemtestNN` 1), then clicks
  its chapter. The tube in hand isn't saved, so the search can't take
  the two clicks as separate actions.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above; the chapters' table
  read from the exe's data. The sound call (`0x427530`, five words,
  `ret 0x14`) takes the name, looped, a word it never reads, a `sound`
  event when it ends, and lip sync; the bench's (0, −1, 0, 0) plays once,
  with neither.
- **Data:** `Leather.Chemist_Set.ac3` and `Leather.Chemist_Chemist.ac3`,
  read with `awe ac2-dump`; `gen_poirot.txt`'s `gen_tests`; `acts.txt`.
- **Pictures:** the bench in act 5, with tubes 3 and 7 filled, drawn with
  `awe page-shot`.
  - Tube 3 taken: it left the rack and showed by the cursor.
  - Put to Blood: Poirot's "not in that chapter", and the tube back on the
    rack.
  - Put to Oils and Waxes: the movie, "candle wax", `chemtest03` 2 and
    `act5chemtest` 1.
- **The tube under a hotspot's cursor** is hidden (`0x4185ed`): in the
  act 5 longplay, the tube shows in the empty ring by the rack and on
  the book's page, and goes when the cursor turns to the cog over a
  chapter.

## Open questions

None.

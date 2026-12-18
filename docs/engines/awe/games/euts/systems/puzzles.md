# Evil Under the Sun: the puzzle screens

> **Status:** done · **Code:** `src/engines/awe/euts/puzzles.cpp`, `src/engines/awe/euts/puzzles.h`, `src/engines/awe/game/scene_page.cpp` (a scene's Bink held, rewound, played once; a puzzle's picture coloured), `src/engines/awe/motoe/puzzles.cpp` (the kinds sent to each game's code), `src/engines/awe/games.h` (`ringBox`) · **Checked against:** the code (`euts.exe`); the phone in act 8, the ride in act 3, the letter in act 5 and the ring box in act 6 drawn with `awe page-shot` · **Confidence:** from the code unless marked

## Overview

A scene's `PUZZ` record makes a puzzle object (`0x437fd8` to `0x4381a7`, by
the kind's name). Three have their own pages:
[fingerboard.md](fingerboard.md) (`finger`),
[chemistry.md](chemistry.md) (`chemistry`) and [timeline.md](timeline.md)
(`map`). This page has the rest:

| Kind | Scene | What |
|---|---|---|
| `phone` | `Poirot.Flat_Phone` | The code dialled at the end of the game |
| `seatractor` | `Ext.Landing_tractor` | The ride across the causeway, not a puzzle |
| `letter` | `Hotel.Gardeners_Letter` | The torn letter from the gardener's bin |
| `puzzlebox` | `Hotel.Linda_Puzzlebox` | Linda's box, locked by four rings of the zodiac |

`save`, `load` and `options` are the menus. Each puzzle object answers
the condition `action <word>`. The phone, the sea tractor, the letter and
the ring box answer false for every word (`0x415bb0`).

The letter and the ring box are not Orient Express's torn letter and
puzzle box. Orient Express's torn letter is the kind `tornletter`, with
20 pieces dragged and turned freely. Its `puzzlebox` is a sliding box
under the same name as Linda's rings.

## How it works

### The telephone

This is the game's last puzzle (`0x434c50`, vtable `0x483ebc`). After the
summation, Poirot asks for the code that controls the Finger of Suspicion
(`8AHPF a`). The flat's telephone opens this scene in act 8 only; before
that it gives `com_fosclue` hints.

**The code** is 4 3 6 4 8 7 (`0x491884`), GENIUS on the dial's letters:
the inventor of the Finger, the clue of act 7.

**On entering** (`0x434c50`):
- The scene's `phonedial` Bink is set to play once, whatever its BNKX
  says.
- It is rewound to its first frame and paused.
- The count of right digits starts at 0. The count isn't kept, so each
  visit starts the code again.

**`action dial <n>`** comes from each finger hole's hotspot (`0x434d10`).
It is ignored while the dial turns.
- **A right digit:** lets the film play (45 frames at 15 a second, 3
  seconds) and counts the digit.
- **A wrong digit:** sets the count back to 0, without taking the digit
  as a first one, and runs `talk 8ahpf c` ("you have dialed the wrong
  number"). The dial doesn't turn.

**Each update** (`0x434da0`): once the turning film has shown its last
frame, it is rewound and paused again. After the sixth right digit,
`talk 8ahpf d` runs. Its event plays the epilogue and the credits, which
end the game.

### The sea tractor

The ride across the causeway (`0x438310`) does all its work when the
scene is entered. It queues two scripts:

1. **One of Will's pieces** (`0x4383c0`), the first that holds:

   | Condition | Script |
   |---|---|
   | `talk 5gnfh02 aaa, !talk com_tractor o` | `talk com_tractor o` |
   | `act >2, !talk com_tractor n` | `talk com_tractor n` |
   | `act <5` | `shuffle com_tractor a 7` |
   | Otherwise | `shuffle com_tractor i 5` |

2. **The arrival.** It goes by the tag `seatractordir`, which the call
   that asked for the tractor sets:
   - `seatractordir` 1 (from the island's phone):
     `fade out, (!tag seatractor04), movie seatractor04, tag seatractor04, (1), scene leather.village_garage 1 0, fade in`
   - Anything else (from Will at the garage):
     `fade out, (!tag seatractor02), movie seatractor02, tag seatractor02, (1), scene ext.landing_landing01 3 0, fade in`

   So each way's arrival film plays the first time only.

The scene has nothing to click: Poirot sits on the deck while the sea
goes by behind it.

### The torn letter

Carrie's letter to the gardener, found in his bin in act 5 (`0x43fff0`,
the kind `letter`).

**The pieces** are 35 pictures, `paper01.png` to `paper35.png`, each
111 by 105. They lie in a grid of five columns and seven rows from
(235, 14): cell *i* is at x = 235 + 111 × (*i* mod 5),
y = 14 + 105 × (*i* / 5). Piece *i* belongs in cell *i*.

**The tags** `tornletter_01` to `tornletter_35` hold the piece in each
cell (0 to 34).
- If `tornletter_01` is missing, the letter is new: each cell is given
  `rand() % 35`, drawn again until it is a piece not yet placed, and the
  tags are written.
- Otherwise the cells are read from the tags, so leaving the scene keeps
  the layout.

**A click** (`0x4401d0`) is ignored once solved or while two pieces
slide. The cell is found by its rectangle alone.
- With nothing picked, the cell is picked and its piece coloured
  (1, 0.75, 1, 0.75) (`0x440245`): red, green and blue as the draw reads
  them (`0x439275`), the fourth unread, so the piece is pink and stays
  opaque, as in the longplay (act 5, its green about 0.79 of the
  piece beside it).
- The picked cell again lets it go.
- Another cell swaps the two: both slide past each other in a straight
  line over 0.8 seconds (`t` falls by 1.25 a second), drawn over the
  others. One of `slidepuzzle1` to `slidepuzzle3` plays, by `rand() % 3`.

**After a swap** (`0x440380`) the two cells' tags are written. When every
cell holds its own piece, the 35 tags are deleted and this runs:

`tag letterregret, fade in full_letter, talk gen_notebook 1, action hideall`

`action hideall` (`0x4404e0`) hides the pieces and runs
`fade out full_letter, fade out, scene hotel.gardeners_01 3 0, fade in`.
With `letterregret` set, the bin can't be searched again.

### Linda's puzzle box

A box in Linda's room in act 6, locked by four rings of the zodiac
around a pointer (`0x434e70`, vtable `0x483f24`, the kind `puzzlebox`).
The rings are `ring01.png` (the inner) to `ring04.png`, all centred
about (511, 383). Each is turned about its picture's middle.

**The tags** `puzzlering0` to `puzzlering3` hold each ring's turn, 0 to 11
signs of 30 degrees. A missing tag is 0. They are never deleted, even
once the box is open.

**A click** (`0x435240`):
- **Without Miss Porter's index cards** (`has indexcards`), nothing
  turns. One of `talk gen_puzzle 1`, `5` or `8` runs, by `rand() % 3`;
  the scene's click handler gives the puzzle the click first
  (`0x418ff0`), then queues the script of any hotspot under it after the
  grumble (`0x4190ed`).
- **With them,** and no ring turning, the click is tried on each ring,
  inner first (`0x4394f0`): the point is turned back by the ring's angle
  and must land on a pixel of its picture that isn't clear. The ring hit
  turns one sign: `ring02` and `ring04` clockwise (+1), `ring01` and
  `ring03` the other way (−1). One of `slidepuzzle1` to `slidepuzzle3`
  plays, by `rand() % 3`.

**The turn** (`0x435110`) takes half a second, its angle moving in a
straight line. Then the ring's tag is written and the box is tried.

**The combination** is (0, 9, 8, 8), from the inner ring out
(`0x4353c0`). With Aries at the top at 0 and the signs following
anticlockwise, those are Aries, Capricorn, Sagittarius and Sagittarius:
the star signs of the four birthdays on the index cards. From a new box
that is 21 clicks at the least. Then this runs:

`talk gen_congratulate 2, fade out, movie puzzlebox, scene hotel.linda_01 3 0, take bookvoodoo, take keymonk, update, fade in, talk gen_discover 8`

The puzzle draws nothing of its own: the scene draws the rings at their
angles.

## In Reluva

- `euts::Phone` holds the count and the film. `ScenePage::openPhone`,
  `phoneAction` and `phoneUpdate` run it, through `pauseLoop`,
  `rewindLoop`, `loopEnded` and `Loop::once`. With nothing drawn (the
  tools) the film isn't loaded, and a turn ends at once.
- `ScenePage::rideSeaTractor` queues the two scripts.
- `euts::Letter` holds the cells and the swap. `ScenePage::openLetter`,
  `letterClick`, `letterUpdate` and `letterAction` run it. The sliding
  pieces are moved through the scene's picture overrides, drawn over the
  others while they move, rather than hidden and drawn by the puzzle.
- `euts::RingBox` holds the turns. `ScenePage::openRingBox`, `ringClick`,
  `ringAt` and `ringUpdate` run it, turning the rings through the
  overrides.
- A picture override has a colour, multiplying the picture's red, green,
  blue and alpha. Orient Express's picked piece uses (1, 1, 0.75, 1).
- `GameInfo::ringBox` sends `puzzlebox` to the ring box for this game,
  and to Orient Express's sliding box for the others.
- `letterStep` and `ringStep` put each right for `awe game-run`'s
  solver, and `phoneStep` dials the code, a digit a turn.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above.
- **Data:** the scenes, read with `awe ac2-dump`; `Act08.txt`'s
  `8AHPF`; `gen_comments.txt`'s `com_tractor`.
- **The longplay:** act 2's rides, found by the tractor's films
  (`seatractor01` at 40:32 and `seatractor04` at 41:08; `seatractor03`
  and `seatractor02` at 64:03 and 64:42). After the first film the
  tractor's scene fades in, Will speaks about a second later, and the
  arrival's film starts only after his last line: the queue's order.
- **Pictures:** drawn with `awe page-shot`.
  - Act 8, the phone: a 4 turned the dial. A 1 brought "you have dialed
    the wrong number". 4 3 6 4 8 7 brought `talk 8ahpf d`.
  - Act 3, `seatractordir` 1: Will's `com_tractor n`, then the
    `seatractor04` film once and the garage.
  - Act 5, the letter: shuffled; a picked piece coloured; two pieces
    caught halfway through a swap. From one swap short, the swap brought
    the whole letter and `talk gen_notebook 1`.
  - Act 6, the box: without the index cards, a grumble. With them, a
    click on the outer ring turned it a sign clockwise. From (0, 9, 8, 7),
    one more click showed Aries, Capricorn, Sagittarius, Sagittarius under
    the pointer and ran `talk gen_congratulate 2`.

## Open questions

None.

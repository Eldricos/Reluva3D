# Evil Under the Sun: the puzzle screens

> **Status:** partial · **Code:** `src/engines/awe/euts/puzzles.cpp`, `src/engines/awe/euts/puzzles.h`, `src/engines/awe/game/scene_page.cpp` (a scene's Bink held, rewound, played once) · **Checked against:** the code (`euts.exe`); the phone in act 8 and the ride in act 3 drawn with `awe page-shot` · **Confidence:** from the code unless marked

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
| `letter` | `Hotel.Gardeners_Letter` | The torn letter: not yet in Reluva |
| `puzzlebox` | `Hotel.Linda_Puzzlebox` | Linda's ring box: not yet in Reluva |

`save`, `load` and `options` are the menus. Each puzzle object answers
the condition `action <word>`. The phone and the sea tractor answer false
for every word (`0x415bb0`).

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

## In Reluva

- `euts::Phone` holds the count and the film. `ScenePage::openPhone`,
  `phoneAction` and `phoneUpdate` run it, through `pauseLoop`,
  `rewindLoop`, `loopEnded` and `Loop::once`.
- `ScenePage::rideSeaTractor` queues the two scripts.
- `letter` and `puzzlebox` still open Orient Express's torn letter and
  puzzle box, which are other puzzles under the same names: to be done in
  step 10.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above.
- **Data:** the scenes, read with `awe ac2-dump`; `Act08.txt`'s
  `8AHPF`; `gen_comments.txt`'s `com_tractor`.
- **Pictures:** drawn with `awe page-shot`.
  - Act 8, the phone: a 4 turned the dial. A 1 brought "you have dialed
    the wrong number". 4 3 6 4 8 7 brought `talk 8ahpf d`.
  - Act 3, `seatractordir` 1: Will's `com_tractor n`, then the
    `seatractor04` film once and the garage.

## Open questions

- **The ride's order.** That Will's talk holds up the arrival queued
  after it, and that the scene's own `fade in` runs first, comes from the
  queue's order, not from play.

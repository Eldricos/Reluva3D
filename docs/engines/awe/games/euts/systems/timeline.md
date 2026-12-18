# Evil Under the Sun: the timeline

> **Status:** done · **Code:** `src/engines/awe/euts/puzzles.cpp`, `src/engines/awe/euts/puzzles.h`, `src/engines/awe/game/scene_page.cpp` (a scene's Bink held and rewound), `src/engines/awe/game/scene_cursor.cpp` (the portrait) · **Checked against:** the code (`euts.exe`); the map in act 5 drawn with `awe page-shot` · **Confidence:** from the code unless marked

## Overview

The timeline is the framed map of Seadrift Island over Poirot's desk
(`Poirot.Flat_Map.ac3`, `PUZZ "map"`), with a mantel clock under it:
- Each suspect is a coloured pin.
- Two winding keys beside the clock step the time back or on through the
  21 times of `Text/Timeline.txt`, 8:00 to 13:00.
- The hands turn to the new time, and each pin whose person's whereabouts
  are known slides to where they were then.
- Clicking a pin shows the person's card; the mouse over one shows their
  portrait.
- The time is kept in the tag `map_time`.

The puzzle class is `0x425fd0` (vtable `0x483b6c`), made for each visit.
The way in is the map on the flat's wall (`Poirot.Flat_03`, from any act),
or Poirot's line `MOVAct05 a a c`, whose event shows it.

Angles are degrees clockwise from twelve; the hands' pictures point up.

## How it works

### Timeline.txt

The file is read on each visit (`0x426890`).
- **The header:** after Name, Color and Condition come the 21 times, each
  `H:MM`.
- **Each line after it:**
  - the person's name;
  - a colour;
  - a condition, with one pair of quotes taken off;
  - 21 places, each `"x, y"`, one per time.
- Reading stops at a line of 4 characters or fewer, or after 20 rows. The
  file has 20.
- **Pins:** the n-th row of a colour (`red`, `green`, `blue`, `yellow`,
  `black`) takes the scene's n-th `pin_<colour>` object. These pins stand
  in a row along the bottom of the frame, a key to who is who. A row of
  another colour has no pin.
- **Pictures:** each row's card and portrait are
  `locations\poirot.flat\cutouts\card_<Name>.png` (the Finger of
  Suspicion's cards) and `cursor_<Name>.tga`.

The conditions are tested each time a pin moves, not when the file is read.
- Arlena, Will, Albert, Hughes and Weston have `1`.
- Every other row needs that person's alibi heard, as `talk` conditions
  on the act 5 and 6 conversations.

### On entering

On each visit (`0x425fd0`):
- The hands turn about their middles (73,73).
- Both keys' Binks go to their first frame and are paused.
- `map_time` is read; when unset, it counts as 0.
- **From act 5 on**, the scene is set to that time (`0x426e10`):
  - each pin whose row's condition holds goes to that time's place, its
    z set to its y as well (and on each step of a winding, `0x42635b`);
    the scene draws by depth, or by z where an object has none
    (`0x413030`), so a pin lower on the map is drawn over one above it.
    They overlap by a few pixels at most (Patrick's over Arlena's,
    8:00 to 10:25);
  - the minute hand turns to minutes × 6;
  - the hour hand turns to minutes × 0.5 + hours × 30;
  - `map_time` is written back.
- **Before act 5** nothing moves: the pins stay in the frame's row and the
  hands at twelve.

### The keys

The two keys are hotspots whose `listB` runs `action prev` or
`action next`.

**The condition `action <word>`** (`0x426810`) is false while winding or
before act 5. Otherwise:
- `prev` holds after the first time;
- `next` holds before the last;
- other words are false.

A key's hotspot works only while its condition holds.

**The verb `action <word>`** (`0x426750`) for `prev` or `next`:
1. Lets that key's Bink play. A scene's video goes on only when Bink's
   own wait says its next frame is due (`0x406502`, for scene videos
   from `0x4066c1`), so the key turns at its 15 frames a second: about
   15 of its 30 in the second's winding.
2. Sets the time being wound to: one back, or one on.
3. Starts a one-second timer.
4. Plays `winding`.

**Each update while winding** (`0x426240`), with t falling from 1 to 0:
- Each value at the old time and the new mixes as
  (1 − t) × new + t × old:
  - the pins whose conditions hold;
  - the hour hand.
- **The minute hand** has three special cases:
  - the same minutes at both times (8:00 to 9:00) make a whole turn,
    forward or back;
  - on to :00 goes to 360 rather than 0;
  - back from :00 starts from 360.
- **At 0:** the key turning is paused where it is, without a rewind. The
  scene is set to the new time, which writes `map_time`.

### The pins

**A click** (`0x426620`, before the scene's hotspots, not while winding):
- **The hit:** the first row whose pin covers the point, with the pin's
  middle 16 by 16 of its 32 counting (from 8 to 24, the right and bottom
  edges left out). It doesn't matter whether the pin has moved: those in
  the key row work too.
- **The card shown** shrinks.
- **A different pin hit:** its card grows from 0, and `card1` plays.
- **The same pin, or none:** no card is selected.

**Cards** grow to half size in a quarter of a second and shrink the same
way (scale ± 2 a second). The puzzle draws them after the scene
(`0x426520`):
- centred on the pin's middle (pin + 16);
- scaled from the top-left at (middle − size × scale / 2): the sprite's
  matrix is made with no scaling centre (`0x439314`, D3DX's
  transformation's seven arguments), so it scales about its origin;
- later rows on top.

**The portrait** (`0x426fe0`, from the cursor's drawing) is the pin's
`cursor_<Name>.tga`, drawn over the cursor at its place. It shows when the
mouse is over a pin and no winding is going on.

### Sounds

| Sound | When |
|---|---|
| `winding` | A key turned |
| `card1` | A pin's card shown |

## In Reluva

- `euts::Timeline` holds the rows, the times and the winding.
  `ScenePage::openTimeline` reads the file (`Timeline.txt` through the
  item tables' reader) and sets the time.
- The pins move and the hands turn through the puzzles' picture
  overrides.
- A scene's Bink loop can be held on its frame, let go on from it, or
  rewound (`pauseLoop`, `rewindLoop`), as the keys need.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above, with the constants
  read from its data.
- **Data:** `Poirot.Flat_Map.ac3` and `Poirot.Flat_03.ac3`, read with
  `awe ac2-dump`; `Text/Timeline.txt`; `Act05.txt`'s `MOVAct05`.
- **Pictures:** the map in act 5, drawn with `awe page-shot`.
  - At 8:00, the five rows with no condition were placed (Arlena at the
    hotel; Will, Albert, Hughes and Weston at Leathercombe), and the
    others were in the frame's row.
  - The right key: the clock half way at 8:30 after half a second, and
    9:00 with `map_time` 1 after it.
  - Arlena's pin clicked: her card grew over it, and her portrait showed
    at the cursor.

## Open questions

None.

# Evil Under the Sun: the Finger of Suspicion

> **Status:** done · **Code:** `src/engines/awe/euts/puzzles.cpp`, `src/engines/awe/euts/puzzles.h`, `src/engines/awe/euts/script.cpp` (`fosvalid`) · **Checked against:** the code (`euts.exe`); the board in act 5 drawn with `awe page-shot` · **Confidence:** from the code unless marked

## Overview

Poirot's actions (talk, observe, eavesdrop, search, assist) are not a
system of their own. They are where the Finger of Suspicion points. The
board is in Poirot's flat (`Poirot.Flat_FOS.ac3`, `PUZZ "finger"`):
- the suspects' cards lie in two piles on the left;
- the player puts one in a dish;
- a finger on the dish spins and stops on the label of the action to take
  with that person.

It is the game's hint system. Each act's table, `text\fos\act<n>.txt`,
says which suspect has a hint and which action it points to.

The puzzle class is built for the scene's `PUZZ "finger"` (`0x43808c`,
constructor `0x40e100`, vtable `0x483628`). Its update gets seconds, and
its draw runs right after the scene's (`0x40306b`), so the cards lie over
the scene.

Angles here are in degrees, 0 pointing right, growing clockwise on the
screen: the draw gives the dish and its card the angle × π/180 as their
roll (`0x40e5d9`, `0x40f5fe`), which the sprite draw turns clockwise with
y down (`0x4391a7`), as Orient Express's sprites; 270 points up, at
Talk. The dish's picture (`dish.png`, at (359,119), 575 by 416) has its
finger pointing right, and the dish turns about its middle (287,208), so
about (646,327) on the screen.

## How it works

### The act's table

The table is read when an act starts (`0x40f050`, from `0x423ed1`), by the
act's number: `act1.txt` to `act7.txt`. There is none for act 8.
- The header line is dropped.
- Each other line is Name, Action, Condition, split at tabs. One pair of
  enclosing quotes is taken off.
- Rows stay in the file's order. No condition is tested on reading.

**`act6.txt`'s line ends.** Each of its lines ends in the bytes 0D 0A 00
0D 0A 00, as if the file was saved with each LF turned into CR LF. The
file is opened as bytes (`0x43f540`, `rb`) and read in two-byte
characters (`fgetws`), so a line ends U+0A0D U+0D00 LF. The reader takes
off a last LF, then a last CR alone (`0x43f6cc`, `0x43f6ed`), which
leaves both strays on the condition:
- the quotes come off a cell only when it starts and ends with them
  (`0x43f740`), so Linda's `"has porterpackage, !has keymonk"` keeps
  them, its first word `"has` is no word the reader knows, and the row
  never holds;
- the others' last word takes the strays, so `talk`, `has` and `tag`
  find nothing (`0x43b280`, `0x41d870`, `0x413560`), and each `!`
  condition always holds.

So in the game act 6's board deals Gladys, Horace, Henry, Patrick,
Barry, Weston and Kenneth (Stephen has no card) whatever has been done,
never Linda, and `fosvalid` always holds in act 6. Reluva reads the file
without the strays, so each row holds as its condition says
([../KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

`fosvalid` (`0x408c3f`, `0x40f200`) holds if any row's condition holds now,
whether or not its name has a card. An empty table gives false. It decides
the flat's way in: `!fosvalid` runs `talk com_flatfinger 3` instead of the
board. It is also the condition of the hints `gen_hints` 07 to 09.

### Dealing

Dealing happens each time the board is entered (`0x40ed20`).

The 21 cards are the scene's objects whose files contain these names, in
this order (index 0 to 20):

> gladys, hilary, henry, rosamund, christine, barry, george, carrie, oakley,
> emily, kenneth, linda, lane, north, patrick, arlena, will, albert, horace,
> weston, hughes

The scene never shows them (`condition "0"`); the puzzle draws them.

For each row whose condition holds now, in the file's order:
- The row's card is the first card whose file contains the Name
  (`0x40f000`).
- A name with no card is logged as `WARNING - Invalid FOS name` (`0x40ef76`).
  That happens for `stephen` in acts 5 and 6.
- A card already dealt is skipped.

The dealt cards make pile A, with the first row's card on top. Pile B
starts empty, and the dish holds nothing.

### The cards

Each card has a rectangle where it can lie (`SetRect` in `0x40e100`). A
card at rest is drawn 4 pixels left and 3 up from its rectangle.

| Place | Rectangle | Drawn at |
|---|---|---|
| Pile A | (55,531)-(245,650) | (51,528) |
| Pile B | (55,378)-(245,496) | (51,375) |
| The dish's bed | (550,266)-(742,387) | (546,263) |

**Mouse down** (`0x40e840`):
- If the finger is pointing (state 2), the dish's card goes back on top of
  the pile it came from (`0x40f440`). The state becomes 0 and a fade of 255
  starts, falling 500 a second. The dish's card is drawn at the fade's alpha
  and the pile's top at the rest: a crossfade of about half a second.
- Otherwise, with no card held, the finger still and no fade, the click
  lifts the top card of pile A if it's inside A's rectangle, else that of
  pile B. It plays `card1`. The puzzle keeps the pile it came from and the
  mouse's offset from that pile's rectangle. The card follows the mouse at
  that offset.

**Mouse up** (`0x40e970`) with a card held: the card's rectangle, at the
mouse less the offset with the picture's size, is tested against the
places.
- **It touches the dish's bed.** The card slides to (546,263) and turns
  from 0 to the finger's angle (taken to -180..180). Then
  `talk com_flatfinger 1, action spin` runs.
- **It touches a pile.** The card goes to that pile; if it touches both,
  to the one it covers more of.
- **It touches neither.** The card goes back to its pile, at speed 7.
- Each case plays `card2`.

A card slides in a straight line: position = t × start + (1 − t) × end,
with t going from 1 to 0 at 10 a second unless said otherwise. When it
arrives (`0x40f8d0`), it goes on its pile or in the dish.

Pile B has no meaning of its own: it is where the player can sort cards.

### The spin

`action <word>` goes to the scene's puzzle (`0x40f270`):
- `spin` starts the spin.
- `endspin` sets state 2, waiting for a click.
- `magnet` comes from the magnet's script.

The condition `action <word>` (`0x40f240`) is false only for `magnet`
while the state isn't 0.

**`spin`** (`0x40f320`):
1. Sets state 1.
2. Works out the answer and throws it away (`0x40f740`). This uses up
   random numbers.
3. Sets the swings left to rand() % 4 + 1, the direction to rand() & 1
   (1 is clockwise), and the swing's end to rand() % 360.
4. Counts this swing's whole degrees (`0x40f890`: a whole turn if the
   finger is already there).
5. Sets the speed to 25 degrees a second and plays `finger` looped.

**Each update** while spinning (`0x40f530`):
- Seconds × speed is added to a count. While the count is 1 or more, the
  finger moves one whole degree its way: below 0 wraps to 359, 360 to 0.
  The loop stops on the swing's end.
- The dish turns to the angle.
- **At the swing's end:**
  - **If swings are left:** the direction flips and one swing is used. The
    next end is the answer if no more swings are left, else another
    rand() % 360.
  - **Otherwise:** the spin ends (`0x40f3e0`). The state becomes 0,
    `finger` stops and `fosbell` plays. Then
    `tag acthintcount +1, talk com_flatfinger 2, action endspin` runs.
- **The speed** eases each swing in and out:
  - 100 − 3 × (25 − n) over its first 25 degrees (n done);
  - the same over its last 25 (n left);
  - 100 otherwise.

So the finger makes one to four swings to random places, each the other
way from the last, and then one more to the answer.

**The answer** (`0x40f740`) comes from the first row, in the file's order,
whose Name is in the dish's card's file and whose condition holds. Its
Action gives the angle:

| Action | Angle | Label on the dial |
|---|---|---|
| talk | 270 | Talk, at the top |
| assist | 342 | Assist, upper right |
| observe | 52 | Observe, lower right |
| search | 127 | Search Room, lower left |
| eavesdrop | 200 | Eavesdrop, upper left |

Then rand() & 1 picks plus or minus rand() % 6 degrees. With no row that
holds, the last swing's end gets the few degrees instead. That can pass
359, which the finger's whole degrees never reach, so the game's finger
would never stop. Reluva wraps it
([../KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

### The magnet

`magnet01.png` (on the desk, `condition "act 5"`, which holds in act 5
alone: `act N` compares the act's number for equality, `0x40873c`) runs `action magnet`
when clicked with the finger still (`0x40f2ac`):
- magnet01 hides, and `magnet02.png` follows the mouse at the grab's
  offset.
- The dish turns to atan2(dx, dy) of the mouse from its middle
  (`0x40f4a0`). That puts the finger 90 degrees clockwise of the mouse:
  with the mouse left of the dish, it points up.
- On release, magnet02 flies back to magnet01's place in a tenth of a
  second. The finger's angle becomes the dish's (atan2's range, so it can
  be negative). Then magnet01 shows again.

The magnet is the trick behind the finger (Hastings' `com_fosclue`).
Nothing else reads it.

### Drawing

Drawing is after the scene (`0x40e3b0`), in this order:
1. Each pile's top card. While fading back to that pile, the card under it
   is drawn first and the top at 255 − fade.
2. The dish's card, turned by the finger's angle about its middle, so
   about the dish's.
3. The card moving, turned by (1 − t) of its turn, or the card held.
4. magnet02 while the magnet is held or flying.

### Sounds

| Sound | When |
|---|---|
| `card1` | A card lifted |
| `card2` | A card let go |
| `finger` | Looped through the spin; stopped at its end and when the board closes |
| `fosbell` | The spin's end |

## In Reluva

- `ScenePage::openFinger` deals the cards when the scene's `PUZZ "finger"`
  opens the puzzle. The other hooks run the rest: `fingerClick`,
  `fingerRelease`, `fingerUpdate`, `fingerAction` and `drawFinger`. The
  board's state is `euts::FingerBoard`.
- The dish turns through the puzzles' picture overrides.
- rand() is the C library's, as Orient Express's puzzles use it
  (`ScenePage::puzzleRand`).
- `fosvalid` asks `GameState::fingerHints`; the tables are cached by the
  act's number.

## Sources and checks

- **Code read:** `euts.exe` at the addresses above.
- **Data:** `Poirot.Flat_FOS.ac3` and `Poirot.Flat_01.ac3`, read with
  `awe ac2-dump`; `text\fos\act1.txt` to `act7.txt`; the dial's labels
  in `fingercloseup.jpg`.
- **Pictures:** the board in act 5, drawn with `awe page-shot`. Emily
  Brewster's card was dealt alone. Dropped in the dish, it brought
  Poirot's line, then the spin, which stopped on Talk, her row's action.
  A click after his second line crossfaded it back to pile A. The magnet
  was dragged left of the dish, turning the finger up.
- **Test:** `awe.unit.euts` "fosvalid".

## Open questions

None.
- **A card dropped during Poirot's line.** A second card dropped into the
  dish before `action spin` runs would take the first one's place, and
  the first would be lost from the piles. Whether clicks reach the board
  during a talk wasn't checked.

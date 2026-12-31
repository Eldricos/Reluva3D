# The Haunting of Majesty Manor: days and suspects

> **Status:** done · **Code:** none: the game's own scripts, run by `src/engines/tgb/script/` · **Checked against:** the original, played whole beside Reluva · **Confidence:** from the code unless marked

## Overview

The game has 15 days of searching rooms, a suspect each; then a round in
the attic for each suspect; and at last the suspects who weren't cleared.
All of it is in the game's scripts (`ghost_hunter/gameScripts/`), so
Reluva has nothing of its own for it. This page says what they do.

## How it works

A number, `$set`, says how far a player is:

| `$set` | What |
|---|---|
| 1 to 15 | A day: 3 or 4 rooms, always the same (`sets.cs`) |
| 16 to 30 | The attic and a suspect's room, in the dark |
| 31 to 34 | The same, for the suspects left |

### A day

- **The list.** Each room picks 10 to 14 of its things at random (a sprite
  whose class is `clutter`). All but two have to be found. Once every room
  of the day is done, the player may stay for those left.
- **Bonus points.** Each of those is a point. At 30, 60 and 90 points the
  player is promoted.
- **Time.** 10 minutes a room, for all of them together. 5 more if there
  are over 35 things in 3 rooms, or over 46 in 4. 5 less after day 8, and
  3 less again after day 12. It beeps at 3, 2 and 1 minute, and each
  second of the last 30.
- **Out of time,** the day starts again, with new lists. In a bonus round,
  only the round ends.
- **Hints.** 5 a day. The pointer becomes a wand for about a minute, which
  clicks more as it comes within 200, 120 and 75 units of a thing on the
  list. It ends when anything's found.
- **Batteries.** One lies in each of the first rooms loaded: 3 rooms on
  day 1, 2 later. Each is a hint more.
- **Wrong clicks** are counted, and one is taken off every 2 seconds. Over
  3, the first time there's a warning. After that each costs 30 seconds.

### The attic

The first time, lightning puts out the lights, and from then on there's
only a flashlight. That's when four suspects are picked, at random, who
won't be cleared.

- **A round** has two rooms, with three things each. One of the attic's
  has to be found, and then all three in the suspect's room. An attic
  thing that was found isn't picked again.
- **Time** is 5 minutes, and there's one hint, which isn't for the attic.
- **In the end** the suspect is cleared, or, for the four, the readings
  are "inconclusive".

### The culprit

The four come again, one a round. Each has an even chance of being the
culprit, and the last is if no other was. The ending is a letter, with a
text for each suspect. The credits are on the menu, and the player is
back on day 1.

## In Reluva

Nothing of its own. The random numbers are the original's
([scripts.md](scripts.md)), so the same seed gives the same lists.

## Sources and checks

- **Where the facts come from:** `sets.cs`, `clutter.cs`, `timer.cs`,
  `hint.cs`, `attic.cs`, `rooms.cs` and `gui_text.cs`, their code listed by
  `reluva-tool tgb script`.
- **How it was checked:** a script of ours played the whole game in both,
  from the logos to the credits, with the same seeds. It ran out of time,
  clicked wrongly, asked for hints, left and came back.
  - What each screen says, its pictures and buttons, the lists, times,
    hints, points and suspects: 6,498 lines, the same but for two that
    are the scanner's random graph.
  - The sounds asked for are the same, but for which thunder and where the
    songs fall.
  - 119 screens. The pointer, the clock and the graph aside, those taken at
    the same moment have the same picture. The rest were a second apart,
    and were looked at side by side.

## Open questions

None.

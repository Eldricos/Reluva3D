# Commander Keen: title, menus, windows and ending, episode 1

> **Status:** done · **Code:** `src/engines/keen/vorticons/title.cpp`, `common_keys.cpp`, `cutscene.cpp`, `src/engines/keen/vorticons/episode1/episode_title.cpp`, `ending.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Everything around the playing: what's shown before a game, the menu, the
windows that keys open, and the ending. The words are read from the player's
program ([where they are](../formats/vorticons-program.md#words)) and text
files.

## How it works

Frames below are the monitor's, 70 a second.

### Before a game

The background of every page is `LEVEL90.CK1`, seen from another column for
each (`0x8ff0`):

| Page | Column | What's over it |
|---|---|---|
| Credits | 104 | the publisher's name rising, then more; once, for 300 steps |
| Title | 2 | two pictures |
| About | 63 | a picture and 11 lines |
| High scores | 84 | the scores, and a turning tile for each part found |
| Ordering | 22 | 18 lines, and a creature that looks about |
| Story | 42 | `STORYTXT.CK1` |

Title, about, scores and ordering take turns, 2,400 ticks each, until a key or
a button is pressed. That leads to the menu (`0x928f`), over the title.

### The menu

Eight lines: a new game, going on with a saved one, story, about, high scores,
ordering, previews and back to the title. Up and down move the cursor, round from either end; a
button, Space or Enter chooses. The second asks for a game from 1 to 9.

### Keys

| Key | What | Where |
|---|---|---|
| F1 | Help, from `HELPTEXT.CK1` | anywhere |
| F2 | Sound on or off | anywhere |
| F3 | Which keys move Keen | anywhere |
| F4 | A joystick's set-up | anywhere |
| F5 | Save as 1 to 9 | on the map; elsewhere it says to do it there |
| Escape | Leave the program or, in a game, go to the title | anywhere |
| Space | The status: score, Keens, parts, keys, shots | in a level and on the map |
| C, T and Space | Gives every key, the pogo stick and 100 shots | in a level and on the map |
| G, O and D | Nothing kills Keen, until pressed again or a level starts; walls on the map don't stop him | in a level and on the map |

While one of these windows is open, the clock and the sound playing stop.
F2 and F3 are kept in
[`CTLPANEL.CK1`](../formats/vorticons-saves.md#settings) (`0x53c0`).

### Texts

`HELPTEXT.CK1` and the others are read in a window, by lines and by pages, until
Escape (`0x9fb2`) ([their form](../formats/vorticons-texts.md)).

### The ending

Once a level ends with all four parts found (`0x818c`):

1. Keen's return to the ship, on the map.
2. The flight, over `LEVEL81.CK1`. The ship's moves are lists of numbers in
   the program, two to a step. A list ends at the first pair that adds up to
   0, which may be one of a level flight the other way.
3. At home, over the picture `FINALE.CK1`: windows of talk, a letter each 6
   frames, and the light in the window of the house.
4. The mothership, and `ENDTEXT.CK1`.

Then comes [the game's end](vorticons-map.md#the-games-end).

## In Reluva

As above, but for F4, which does nothing: a joystick or pad is set up in the
launcher ([differences](../games/keen1/KNOWN_DIFFERENCES.md)). F3's keys count
beside the launcher's.

## Sources and checks

- **Where the facts come from:** episode 1's program, at the addresses given.
- **How it was checked:** the same keys were given to the original in DOSBox
  and to Reluva (`reluva-tool keen play`), and their pictures compared: the
  menu, each window, the pages, the map's windows, the game's end, and every
  part of the ending.

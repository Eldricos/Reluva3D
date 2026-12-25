# Paganitzu: sounds

> **Status:** done · **Code:** `src/engines/paganitzu/game/sounds.cpp` · **Checked against:** the code only · **Confidence:** from the code

## Overview

The game plays on the PC's speaker: short beeps as Al walks, picks things up
and is hurt, and a fanfare. There's no music, and no sound files: each sound
is a statement or two in the program.

## How it works

Each part has one routine for all its sounds, given a number: `0986:2ac0` in
`paga1.002`, `0cee:1ec9` in `paga2.002` and `0bc7:1e92` in `paga3.002`. The
latter two also wait for a key or a time; they make a sound when their other
number is 3. Each does nothing with the sound turned off.

A sound is BASIC's `SOUND` statements (a frequency in Hz and a time in ticks
of 1/18.2 second) or a `PLAY` tune. How those sound is on
[the PC speaker's page](../../../common/audio/pc-speaker.md).

| Number | Part 1 | Part 2 | Part 3 |
|---|---|---|---|
| 1 | 4000 for 0.5, 6000 for 0.5 | 4000 for 0.5, 6000 for 0.1 | as Part 2 |
| 2 | 1000 for 0.05 | the same | the same |
| 3 | 40 for 0.05 | the same | the same |
| 4 | `mfo4l20t150cdefgmb` | the same | the same |
| 5 | `mbl64t255o2fgo1fg` | 100 for 0.2, 50 for 0.2 | as Part 2 |
| 6 | `mbl64t255o2fgo1fg` | the same | the same |
| 7 | 4000 for 0.05, 1000 for 0.05 | the same | `mbt255l64o4ceo3ce` |
| 8 | `mbt255l64o3acego4acego5aceg` | `mbt255l64o3acego2acego1aceg` | none |
| 9 | 1100, 1200, 1300 for 1 each | 1000 for 0.5, 1900 for 0.5 | none |
| 10 | 1100, 1200, 1300 for 1 each | the same | the same |
| 11 | 600, 400, 200 for 0.5 each | the same | the same |
| 12 | 5000 for 0.05 | the same | the same |
| 13 | silence for 0.5 | the same | the same |
| 14 | 200 for 0.05 | 1000 for 0.05, 1900 for 0.05 | 100 for 0.5, 1000 for 0.5 |
| 15 | 200 for 0.05 | the same | the same |
| 16 | 400 for 0.05 | the same | the same |
| 17 | 100 for 0.5, 1000 for 0.5 | the same | the same |
| 18 | 40 for 0.05, 140 for 0.05 | the same | the same |
| 19 | | none | none |

A tune with `mb` plays on while the game does; the fanfare, with `mf`, holds
it until its end.

## In Reluva

`makeSound` gives a sound by its part and number. The data viewer's fourth
page plays each, and `reluva-tool paganitzu sounds` lists their lengths.
Nothing plays them in a game yet.

## Sources and checks

- **Where the facts come from:** the routines above.
- **How it was checked:** each routine's table was followed for every
  number. The sounds haven't been compared with the original's.

## Open questions

- What each sound is for.

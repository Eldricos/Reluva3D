# Paganitzu: sounds

> **Status:** partial · **Code:** `src/engines/paganitzu/game/sounds.cpp`, `src/engines/paganitzu/audio/speaker.cpp` · **Checked against:** the code only · **Confidence:** from the code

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

### What each is for, in Part 1

| Number | When |
|---|---|
| 1 | A gem taken |
| 2 | Each step |
| 3 | A boulder pushed; a puff of dust |
| 4 | An extra life; a code taken |
| 6 | A wall broken |
| 8 | A boulder into water; room 15's pipe breaking |
| 10 | The way out opening |
| 11 | A spear or a wall stopping |
| 12 | A wall sliding |
| 15 | The end of a death; the wig landing |
| 16 | Points for a room being counted |
| 17 | A key or the wig taken; a code's digit typed |
| 18 | Al dying |

Its game never plays 5, 7, 9, 13 or 14.

### What each is for, in Part 2

| Number | When |
|---|---|
| 1 | A gem taken |
| 2 | Each step |
| 3 | A boulder pushed |
| 4 | A life; a code taken |
| 5 | A lever moving |
| 6 | A wall broken |
| 8 | A boulder into lava |
| 9 | An amulet taken |
| 10 | The way out opening |
| 11 | A wall closing; the walls of room 15 stopping; the way out of room 17 moving; Al's hat landing, as he slips |
| 12 | Al going through the way out; the walls of room 15 sliding |
| 14 | An amulet put down |
| 15 | The end of a death; a puff of dust |
| 16 | Points being counted |
| 17 | A key taken; a code's digit typed |
| 19 | Things blown away or turned into others: each of six steps, a note of 40 to 1039 Hz for 0.05, drawn by lot. The routine makes it from no table |

Its game never plays 7, 13 or 18. Those of Part 3 haven't been looked at.

### Tunes

None holds the game: they all play on while it does, the fanfare too, as its
`mf` has given way to `mb` by its end
([the PC speaker's page](../../../common/audio/pc-speaker.md)). *(confirmed)*
Until the game's first tune, though, a beep waits for the one before it to
end. The title's program starts with `mb`, so its sounds never hold it unless
too many wait. *(from the code)*

### Around the game

The title's program has no routine of numbered sounds. It beeps as a
[name is typed](score-and-lives.md#the-high-scores), and the ending has
[lightning](ending.md#lightning). In Part 2's ending the dagger strikes with 100
and then 40 Hz, for 0.5 each (`0746:2f39` in `paga2.001`).

## In Reluva

`makeNotes` gives a sound's notes by its part and number, and `makeSound` the
sound of them. In the game `Speaker` plays them one after another, and
holds the game where the original would wait. The data viewer's fourth page
plays each, and `reluva-tool paganitzu sounds` lists their lengths.

## Sources and checks

- **Where the facts come from:** the routines above.
- **How it was checked:** each routine's table was followed for every
  number. That the fanfare doesn't hold the game was seen in a film of the
  original: the points are counted while it plays. The sounds themselves haven't
  been compared with the original's.

## Open questions

- What each sound is for in Part 3.

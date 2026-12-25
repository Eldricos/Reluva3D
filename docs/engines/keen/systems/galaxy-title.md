# Commander Keen: the title, the help and the ending, episodes 4 and 5

> **Status:** partial · **Code:** `src/engines/keen/galaxy/title.cpp`, `help.cpp`, `texts.cpp` · **Checked against:** episode 4 running, by its screens · **Confidence:** confirmed unless marked

## Overview

What's shown when nobody plays, and the pages of text: help and the ending.
Worked out from episode 4, whose addresses these are.

## How it works

### The round

It goes round until a game starts (`0x03b9b`): the opening, demo 0, the story,
demo 1, the high scores, demo 2, demo 3. A key opens
[the menus](galaxy-control-panel.md), and F1 the help. After a game come the
high scores, then the title for 420 ticks.

### The opening

1. The giant letters of "Commander" come in from the right while "Keen" goes by
   from the left, a pixel or so a tick (`0x042bc`). Behind them, four pictures
   of who made it come up, stay 200 ticks and go on up (`0x041a8`).
2. Both shrink to an eighth in 30 ticks, to their place on the title
   (`0x04905`).
3. The title comes a few dots at a time from the top down (`0x04be4`), and
   stays 420 ticks.

A key skips to the title.

### The story

The text goes up over a picture and leans away: each row of the screen
shows a wider row of the text, drawn narrower (`0x052b4`). It moves a row every
4 ticks, to song 12, in letters of its own font.

### High scores

Level 19 with the names written on its tiles, in which demo 4 waits. An entry
has a name, a face for each council member rescued, and the score. It goes by
the score, then by who was rescued.

### Help

Four texts to choose from with a hand, then their
[pages](../formats/galaxy-texts.md). Up, left and Page Up go back, down, right
and Page Down on; Escape leaves. The page's number stands below.

### The ending

The last text, page by page, to level 7's song (`0x09c7d`). Two pictures of a
key take turns every 70 of the monitor's pictures. Some pictures come after
a time, and the page is drawn bit by bit for them. The high scores follow.

## In Reluva

- **The screen that the program starts with,** which says what the computer
  has and waits for a key, is skipped. The data viewer shows it.
- **The story's picture** is there at once; the original uncovers it row by
  row.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE`, at the addresses given.
- **Checked** against episode 4 in DOSBox: the title, a name entered and the
  nine pages of the ending match pixel for pixel.
- `keen.engine` shows a made-up game's title and scores; `keen.unit.galaxy`
  covers pages drawn bit by bit, and `keen.unit.episode4` the scores' order.

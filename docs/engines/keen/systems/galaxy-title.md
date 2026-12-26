# Commander Keen: the title, the help and the ending, episodes 4 and 5

> **Status:** done · **Code:** `src/engines/keen/galaxy/title.cpp`, `help.cpp`, `texts.cpp` · **Checked against:** both episodes running, by their screens · **Confidence:** confirmed unless marked

## Overview

What's shown when nobody plays, and the pages of text: help and the ending.
Addresses are episode 4's; episode 5's program has the same code elsewhere.

## How it works

### The round

It goes round until a game starts (`0x03b9b`; `0x03b95` in episode 5): the
opening, demo 0, the story, demo 1, the high scores, demo 2, demo 3. A key
opens [the menus](galaxy-control-panel.md), and F1 the help; but after an
opening cut short, F1 at the title opens the menus too. After a game come the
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

The picture comes up on a black screen a row at a time, from the last to the
first: the program makes ready how each row of the text leans, and shows that
row of the picture when it has. So it's as fast as the computer. Then the text
goes up over it and leans away: each row of the screen shows a wider row of the
text, drawn narrower (`0x052b4`). It moves a row every 4 ticks, to level 12's
song, or in episode 5 level 17's, in letters of its own font.

### High scores

A level of its own, 19 or in episode 5 15, with the names written on its tiles,
in which demo 4 plays. An entry has a name, in episode 4 a face for each
council member rescued, and the score. It goes by the score, then by how many
were rescued.

### Help

Four texts, or episode 5's five, to choose from with a hand, then their
[pages](../formats/galaxy-texts.md). Up, left and Page Up go back, down, right
and Page Down on; Escape leaves. The page's number stands below.

### The ending

The last text, page by page, to level 7's song (`0x09c7d`), or in episode 5
level 14's (`0x0ebf7`). Episode 5 has two, one for when the fuse on the moon
was broken as well. Two pictures of a key take turns every 70 of the monitor's
pictures. Some pictures come after a time, and the page is drawn bit by bit for
them. The high scores follow.

## In Reluva

- **The screen that the program starts with,** which says what the computer
  has and waits for a key, is skipped. The data viewer shows it.
- **The story's picture** is uncovered in three quarters of a second, by
  choice: about as fast as a computer of the time, at 3 million instructions a
  second.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE` and `KEEN5E.EXE`, at the
  addresses given.
- **Checked** in DOSBox: the title, a name entered and the ending of each
  episode, nine pages in 4 and in both of 5's, match pixel for pixel; and of
  episode 5 the menu of its help and the first page of each text.
- **The story's picture** took 0.38 seconds to uncover in DOSBox at 6 million
  instructions a second, twice the speed that Reluva goes by.
- `keen.engine` shows a made-up game's title and scores; `keen.unit.galaxy`
  covers pages drawn bit by bit, and `keen.unit.episode4` the scores' order.

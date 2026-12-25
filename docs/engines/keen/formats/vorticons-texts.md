# Commander Keen: episodes 1 to 3's texts (`HELPTEXT`, `STORYTXT`, `ENDTEXT`, `PREVIEWS`)

> **Status:** decoded · **Code:** `src/engines/keen/vorticons/text.cpp` · **Checked on:** the three games' texts, release 1.31 · **Confidence:** from the code unless marked

## Overview

The help, the story, the ending and what's said of the other episodes: files
in episode 1, and the same inside the program in
[2 and 3](vorticons-program.md). The game scrolls each through a window.

## Layout

Text in the PC's own letters (code page 437), up to a 1Ah. A line starting
with `~` is a heading. Lines end with a return and a line feed.

## Behaviour

**Where lines end** (0xb364 in episode 1). A line's end in the file is only a
space on the screen, so that the game can set the width:

- Two in a row are kept: a paragraph's end, with an empty line after it.
- A 1Fh ends a line and keeps it so.

**Breaking** (0xb4df): lines are up to 38 letters, broken at the last space
that fits, or where the width ends if there's none. There can be 200.

**Drawing** (0xb243): letters are [`EGALATCH`'s](vorticons-graphics.md),
from the sixth column. A heading is drawn without its `~`, in the letters
128 further on, which are the same in another colour.

## In Reluva

`layOutText` gives the lines, and which are headings. The data viewer and
`reluva-tool keen export` show them as pictures.

## Sources and checks

- **From the code:** episode 1's program; the texts themselves, read.
- **Checked:** the lines of help on two screens of each game in DOSBox are
  Reluva's, letter for letter in the same places. The other texts were looked
  at.
  `keen.unit.vorticons` covers ends of lines, breaking and headings; the
  game-files tests keep a digest of each text and count its lines.

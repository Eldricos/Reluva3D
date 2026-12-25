# Commander Keen: episodes 4 and 5's texts

> **Status:** decoded · **Code:** `src/engines/keen/galaxy/text.cpp` · **Checked on:** the two games' 14 texts, release 1.4 · **Confidence:** from the code unless marked

## Overview

The help, the story, the ordering pages and the endings: seven texts in each
game's [`EGAGRAPH`](galaxy-graphics.md). Commands among the words set them out
on pages with pictures.

## Layout

Text, in lines ended by a return and a line feed. Before each page is `^P`;
after the last, `^E`. Commands are a `^` and a letter, large or small:

| Command | What it does |
|---|---|
| `^P` | starts a page |
| `^E` | ends the text |
| `^C`*n* | the colour from here on, one hexadecimal digit |
| `^G`*y*`,`*x*`,`*part* | draws a picture |
| `^T`*y*`,`*x*`,`*part*`,`*ticks* | draws a picture after a time |
| `^B`*y*`,`*x*`,`*width*`,`*height* | clears a part of the page |
| `^L`*y*`,`*x* | goes on from a line and a place on it |

The rest of a command's line is passed over, but for `^C`'s: the text goes on
right after its digit.

## Behaviour

Places are episode 4's (0x915a to 0x97c2); episode 5's code is the same.

- **The page** is 18 lines, 10 pixels apart from 10 down, between 10 pixels
  from the left and 10 from the right.
- **Words** are under 80 letters, in the font 10 high. One that doesn't fit
  goes on the next line. A space is 7 pixels, and as many are kept as there
  are.
- **Pictures** push the text aside: on the lines beside one, the text starts
  8 pixels after it if it's on the left half, or ends 8 before it if on the
  right.
- **Colours** are drawn so that the background, 4, is taken into account: a
  colour is mixed with it by exclusive or. A page starts with colour 10,
  seen as 14.
- **Around the page** are four pictures, parts 80 to 84 in episode 4 and 28
  to 32 in episode 5: the top, the left, the right, and one of two for the
  bottom. The help's has a place for the page's number, "pg 2 of 15", written
  at (218, 186).

## In Reluva

`layOutText` gives the pages, their words and pictures in their places, and
`drawPage` draws one, or its first parts where a picture has a time. [The
game's help and ending](../systems/galaxy-title.md#help) show them, with their
number. The data viewer and `reluva-tool keen export` show each page as it is
in the end, without it.

## Sources and checks

- **From the code:** both programs. The commands are also seen in the texts.
- **Checked:** the first two pages of help in each game match DOSBox's
  screen pixel for pixel, but for the page's number. `keen.unit.galaxy` covers
  each command and the text's going round pictures; the game-files tests
  count every text's pages and words and keep digests.

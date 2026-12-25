# Tile Puzzle: a story

> **Status:** decoded · **Code:** `src/engines/tilepuzzle/formats/story.h` · **Confidence:** Reluva's own

## Overview

A story is told before or after a level, or at the end of a game: pages of
text, with a picture each if the game has them. It's a text file in the game's
folder, which [`game.pack`](pack.md) names. The editor writes them
([editor.md](../systems/editor.md#writing-a-story)), under `stories/`.

## Layout

Text, in UTF-8. Empty lines and lines that start with `//` are skipped. The
editor doesn't keep those lines when it saves.

```text
tilepuzzle story 1
music: music/tale.mid
picture: story/arrival.png
text: The river fell with the drought, and there it was:
text: a stair, going down.
page:
text: Nobody had lit the torches. They were burning.
```

| Line | What |
|---|---|
| `tilepuzzle story 1` | Has to be the first line |
| `music:` | A [tune](sounds.md#tunes) for all of it; `none` for silence; without one, what's playing goes on |
| `text:` | A line of the page. An empty one leaves a line free, and a second space after the colon starts the line further in; spaces at its end don't count |
| `page:` | Starts the next page. A story has 200 at most |
| `picture:` | The page's picture |

### Text

A line longer than 48 characters goes on in the next row, broken at a space. A
page has room for 14 rows, or for 6 under a picture. One with more goes on on
another screen, with the same picture.

### Pictures

PNG files of at most 320 by 200 pixels and 1 MB. Each pixel gets the nearest of
[the palette's](tiles.md#the-palette) 16 colours, and see-through ones are black.

A picture of up to 124 pixels high is above the text. A higher one has the text
in a box over its foot. Without text, it's in the middle of the screen.

## Behaviour

- When stories are told is in [play.md](../systems/play.md#stories).
- A page with neither text nor a picture is passed over, and a story without
  any other page isn't told.
- A story that's missing or has a mistake doesn't stop the game: it isn't
  told. Its line in `game.pack` stays, and saving the game in the editor leaves
  its file alone. The editor and `reluva-tool tilepuzzle check` say what's
  wrong, and one that isn't there is named in the launcher too, under *Missing
  Content*.
- A picture that's missing, too large or broken is left out, and the page told
  without it, if it has any text. After ten such pictures, a story is told
  without the rest of its pictures.

## In Reluva

`parseStory` and `writeStory` read and write the file, `drawStory`
(`render/story_page.h`) draws a page for the game and the editor alike, and
`ui/story_screen.h` tells a story, reading each picture as its page comes. A
picture's size is read from its header before it's decoded, and its rows are
unpacked first, up to 1 MB: a small file can hold a huge one, or take very long.

## Sources and checks

- **Where the facts come from:** the format is this engine's own.
- **How it was checked:** `tilepuzzle.unit.stories` writes stories and reads
  them back, tries ones with mistakes, and pictures too large or cut short.
  `tilepuzzle.engine` writes three in the editor and has them told.

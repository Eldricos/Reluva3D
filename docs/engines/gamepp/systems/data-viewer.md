# Game++: the data viewer

> **Status:** done · **Code:** `src/engines/gamepp/pages/viewers.h`, `src/engines/gamepp/pages/viewer.cpp`, `src/engines/gamepp/pages/file_pages.cpp`, `src/engines/gamepp/pages/media_pages.cpp`, `src/engines/gamepp/pages/view_pages.cpp`, `src/engines/gamepp/pages/picture.cpp` · **Checked against:** US retail 1.0's files · **Confidence:** confirmed unless marked

## Overview

A look at what the game's archives hold, its cut scenes and its music, in
`reluva-viewer` (`reluva-viewer <folder>`). The original has nothing like it.

## How it works

Tab goes to the next page and Shift+Tab to the last one; Esc leaves. Each
page is a list of files with one open: Left and Right step through it,
Page Up and Page Down by ten, Home and End go to its ends. After `/`,
letters typed find a file by a part of its path; Enter ends it. Up, Down,
Space and the wheel move through lines of text.

| Page | What it shows | Its own keys |
|---|---|---|
| Archive | How many files of each kind the two archives have, and their size | |
| Model | Each model with its textures, lit | C, V: an animation of as many joints; Space: stop it; B: the joints; drag, wheel: turn, zoom |
| Landscape | The heights, in the colours of one of the other maps | M: which map; W, A, S, D: the cell whose view is shown; drag, wheel |
| Texture | Each picture, over checks | |
| Font | Every character | |
| Text | A file's texts, with their numbers and names | |
| Sound | Sound effects and speech, as a curve | Space: play, stop |
| Movies | The cut scenes, if they're in the game's folder, with their sound | Space: play, stop; `.`: the next frame |
| Music | A piece's parts, the jump that loops it, and where it is | Space: play, stop; E: go on past the loop's end; K: skip 10 seconds |
| Script | An object's script as text | N: the commands' names, from the game's program |

## In Reluva

- **Drawn in software**, at 960 × 720, so pictures are the same on every
  computer. What's half see-through is drawn whole or not at all.
- **An animation is offered by its joints' number alone**: nothing in the
  files says which model it's for, so some don't suit.
- **The ground is drawn at its finest level.** All of it at once is slow
  on some computers.
- **A cut scene goes forward only**: each frame is made from the ones
  before it.
- `reluva-tool gamepp view` types keys into the viewer without a window,
  and saves what it shows.

## Sources and checks

- **Where the facts come from:** the pages of [formats/](../formats/),
  [sanm.md](../../../common/video/sanm.md) and
  [imuse.md](../../../common/audio/imuse.md).
- **How it was checked:** each page looked at with the game's files, in
  pictures. `gamepp.engine` goes through all of them with made-up files,
  and `gamepp.gamedata.viewer` with the game's. It hasn't been used in a
  window by a person, nor its sounds listened to.
- **Confidence:** confirmed.

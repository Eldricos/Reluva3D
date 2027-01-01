# Director: the stage

> **Status:** partial · **Code:** `src/engines/director/stage/score_player.cpp`, `src/engines/director/stage/painter.cpp` · **Checked against:** Battlegammon's opening, menus and boards, and a recording of the original · **Confidence:** from the code unless marked

## Overview

How a movie's score becomes a moving picture with sound: what each frame
draws, how long it stays, and what plays beside it. What the score's file
holds is in [score.md](../formats/score.md). Addresses are in Director 6's
player as Battlegammon has it, `Battlegammon.exe`, loaded at 0x400000.

## How it works

### Drawing a frame

The stage is filled with its colour, then the sprites are drawn from the
first channel to the last. A bitmap is placed by its registration point; a
film loop and a film by their middle *(inferred)*, as the boards and the
film fit their places so; a field by its top left corner *(inferred)*. A
bitmap is stretched to its sprite's size only where the sprite is marked
so, and else keeps its own ([score.md](../formats/score.md#a-sprites-record)).
A film loop and a film always are *(inferred)*. A field is filled with its background
colour under the ink Copy *(confirmed)*, as high as its box, which cuts off
its text too ([cast-members.md](../formats/cast-members.md#fields)). The
spaces it begins with count *(confirmed)*.
Its first style's line height and ascent place the lines, and its size is
the letters' own in pixels *(inferred)*, as 12 has an ascent of 12 and
lines of 16.

What of a picture is left out depends on the sprite's ink (0x401f44):

| Ink | What isn't drawn |
|---|---|
| Copy | nothing |
| Matte, Blend | the white that is joined to the picture's edge; white within it stays |
| Background Transparent | every pixel of the background colour |

A sprite marked as mixed is blended whatever its ink. The rest of what is
drawn then counts `255 - blend` parts in 255. A sprite without the mark is
solid, even if it has a blend.

### Tempo

A frame's tempo stays until another frame sets one. It is 15 frames a
second at first (0x43b4d3). A frame lasts `1000 / tempo` whole milliseconds
(0x439d6c), so 66 at 15 and 33 at 30. The time runs from before the frame
is drawn, its transition included (0x43c781): a transition longer than the
frame takes the place of its time.

### Waiting

A frame can also wait, for one thing (begun at 0x4bec29, asked about at
0x4bed40):

| What | Until |
|---|---|
| seconds | they have passed |
| a click or a key | there is one |
| the end of a sound | its channel isn't busy |
| the next cue point of a sound or a film | the cue point; the end if there's none *(inferred)* |

None of Battlegammon's sounds or films has a cue point.

### Sounds

A score has two sound channels. A sound starts in the first frame that has
it and isn't started again while the frames after it have the same one
*(inferred)*: the opening's goes on through ten. It stops when the channel
is empty or has another *(inferred)*. A film brings its own sound,
outside the two channels.

### Film loops and films

A film loop shows one of its frames for each frame the movie enters, and
goes round *(inferred)*. A frame gone to again counts, so a loop moves
while the movie stays where it is. A film runs by the clock at its own
rate *(confirmed)*: in a recording all seven keep time to their end within
a tenth of a second.

### Transitions

Battlegammon has one kind, 26, "Dissolve, patterns" *(published)*. The
player has 65 patterns of 8 by 8 pixels for it (`PAT#` 1413, named
"Dissolves"), from none to all, each with one pixel more than the last:
the usual ordered dither. That the patterns follow each other evenly over
the transition's time is *(inferred)*.

## In Reluva

In `src/engines/director/stage/`:

| File | What |
|---|---|
| `score_player.cpp` | `ScorePlayer`: goes from frame to frame by the caller's clock, with the channels' films, loops and sounds |
| `painter.cpp` | `Painter`: draws a frame |
| `pictures.cpp` | the bitmaps in full colour, kept while there's room, and the white around each |
| `text_painter.cpp` | a field's text, in Reluva's own Arial ([truetype.md](../../../common/truetype.md)) and in the first of its styles |
| `film.cpp` | an AVI film with its sound |
| `dissolve.cpp` | the pattern dissolve, its patterns worked out rather than stored |

A stretched picture takes the nearest pixel up and to the left, and a
blend is rounded to the nearest *(guessed)*. A film loop's own ink has no
effect *(guessed)*. A frame that is late by more than a quarter of a
second isn't made up for.

Waiting for a click or a key and transitions of other kinds aren't done
yet; Battlegammon has neither. What can't be drawn or played is logged
once, by its number. What scripts change on the stage is in
[lingo.md](lingo.md).

`reluva-tool director play <movie> <label>` plays without a window or the
scripts up to a label, and lists the frames with their times. The data
viewer's score page draws frames with the same `Painter`, with a red
outline for what it can't draw.

## Sources and checks

- **Where the facts come from:** the player's disassembly, at the
  addresses given. Director's own names for the inks and the transition
  are *published*, in the manuals of the time.
- **How it was checked:** `director.unit.stage` plays and draws movies
  made in code: each ink, blending, stretching, a loop's frames, every
  step of the dissolve, and a wait of each kind to the millisecond. The
  dissolve's patterns were compared with the player's 65 and are the same.
  Battlegammon's opening was watched to its menu: the film's last picture
  is the menu's own, in the same place. The opening, the films, the three
  boards and the credits were compared with a recording of the original
  ([REVERSE_ENGINEERING.md](../games/battlegammon/REVERSE_ENGINEERING.md#the-recording)).

## Open questions

- How a blend is rounded, and which pixels a stretched picture takes.
- Whether a sound is cut off when its channel is emptied.
- What the ink of a film loop's own sprite does to what is in it.
- What Background Transparent clears with another background colour than
  white. 456 sprites in film loops have colour 2.

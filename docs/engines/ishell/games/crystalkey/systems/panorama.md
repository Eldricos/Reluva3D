# The Crystal Key: looking around

> **Status:** partial · **Code:** `src/engines/ishell/game/panorama.cpp` · **Checked against:** a recording · **Confidence:** from the code unless marked

## Overview

An element of type `cVRElement` shows a [scene](../formats/scenes.md): the
player drags to look around, and clicks hot spots to move. QuickTime does
the drawing, the dragging and the links; the plugin `iVRPro_1.0.dll` runs
the document's events, whose scripts do the rest.

## How it works

### The view

A cylinder seen from its middle. The field of view is the angle from the
view's top to its bottom; the tilt is held so that neither goes past the
picture's: in the recording it stops with its edge at 44 degrees, the
picture's.

The element begins at `CurrentNode`, else at the scene's first node, and a
node at its own angles.

### Hot spots

The document lists the nodes (`NodeList`) and their hot spots again, with
the events of each. A press runs `cMouseDownEvent` of the hot spot under
the pointer, letting go `cMouseUpEvent`, and coming over one or leaving it
`cMouseEnterEvent` and `cMouseLeaveEvent`. A hot spot with none of its own
leaves it to the node's, if the node is `HandleOrphan`.

A `link` in the scene is followed on a click, after any script: the plugin
runs the events, then passes the button on to the scene *(from the code)*.
Of the game's hot spots, 45 have a link and no script. Six have both: four
lead into the cone by the link, where the script only changes the sound,
and two by either, to the same node.

The game's scripts take it for a click only if the button was held under
half a second and the view hasn't turned.

### Changing nodes

`cVRToChangeEvent` runs before the old node is left (`Action` 2) and after
the new one is entered (1): the node's own event, else the element's.

### Turning by command

`cSetVRCommand` sets, adds to or takes from the pan, the tilt or the field
of view, and goes to a node by its number, or the first (-2).
`cDoVRTransitionCommand` then turns the view from what was shown last to
what was set, over a time. The worlds do it before a film, so that it
begins as the view ends ([moves.md](../formats/moves.md)).

### Dragging

Each axis is by itself. With the button held, the view turns by the
pointer's distance from where it was pressed, less 2 pixels, times 0.0086
of the field of view a second *(seen, not traced)*. It begins at 0.42 of
that, and reaches it in 0.6 seconds *(seen, not traced)*. The original
does it in steps, about 32 a second with the pointer still. Each move of
the pointer is a step more, and starts the growing again, so a modern
mouse turns the view much faster while it moves than while it's held.

### The swing

Equal steps of a little over 2 degrees, about 32 a second, without
starting or ending gently *(seen, not traced)*. The number of steps is
half the larger of the pan's and the tilt's degrees, rounded down: 43.6
degrees took 21, 27.6 took 13, 13.5 took 6, and 9.2 took 4. The documents
ask for `transitionSpeed` 5. By this rate, one over 77 degrees goes on
past the 1.2 seconds the worlds wait for it *(inferred)*.

### Pointers over a scene

QuickTime's own, not the element's `Cursor` *(seen, not traced)*:

| When | Pointer |
|---|---|
| Off the hot spots | A ring with a dot in it |
| Over one, with a link or only a script, in a panorama or a still | The ring, with a hand |
| Dragging | An arrow from a small ring, in one of eight directions; a barred one when the view can't tilt further that way |
| Dragging, over a hot spot | A wide arrow, up |

## In Reluva

`Panorama` (`src/engines/ishell/game/panorama.h`) draws the view, a point
of the picture worked out for every eighth pixel and evenly between.

- **Dragging and swinging** go as fast as the original's, but evenly with
  every picture, not in steps. Moving the pointer adds nothing
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).
- **The pointers** are Reluva's own drawings of the same things. A drag
  shows an arrow past 4 pixels; the original's limit is between 3.6 and 6.
- **Zooming** with Shift and Ctrl is by 0.6 of the field of view a second
  *(guessed)*.

## Sources and checks

- **Where the facts come from:** the classes `cVRElement`, `cVRMovie` and
  `cPanorama` of `iVRPro_1.0.dll`; the worlds' documents.
- **The recording:** part 8 of the
  [playthrough](../REVERSE_ENGINEERING.md#sources). The scene's own
  picture was fitted to each frame, which gives the view within a tenth of
  a degree, and the pointer was found in it. The speeds are from 5 swings,
  and 16 stretches of dragging with the pointer still: 14 fit the rate
  above within a fifth, and where the other two were pressed isn't
  certain. Each pointer was set against the scene's hot spots where it was.
- **How it was checked:** every hot spot of the five scenes was clicked with
  `reluva-tool ishell play`, and the first world walked by eye.
- **Tests:** `ishell.unit.panorama`, `ishell.unit.runtime`.

## Open questions

- How fast QuickTime zooms: the recording doesn't show it.
- Whether a long swing is as fast: the longest measured was 52 degrees.

# The Crystal Key: looking around

> **Status:** partial · **Code:** `src/engines/ishell/game/panorama.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

## Overview

An element of type `cVRElement` shows a [scene](../formats/scenes.md): the
player drags to look around, and clicks hot spots to move. QuickTime does
the drawing, the dragging and the links; the plugin `iVRPro_1.0.dll` runs
the document's events, whose scripts do the rest.

## How it works

### The view

A cylinder seen from its middle. The field of view is the angle from the
view's top to its bottom; the tilt is held so that neither goes past the
picture's *(inferred)*.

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

## In Reluva

`Panorama` (`src/engines/ishell/game/panorama.h`) draws the view, a point
of the picture worked out for every eighth pixel and evenly between.

These are Reluva's own, as QuickTime's aren't known:

- **Dragging** turns the view as fast as the pointer is far from where it
  was pressed, by the field of view, past 4 pixels *(guessed)*.
- **A swing** takes a second, the shorter way around, starting and ending
  gently *(guessed)*. The worlds wait 1.2 seconds for it.
- **Zooming** with Shift and Ctrl is by 0.6 of the field of view a second
  *(guessed)*.
- **The pointer** over a hot spot is a finger *(guessed)*.

## Sources and checks

- **Where the facts come from:** the classes `cVRElement`, `cVRMovie` and
  `cPanorama` of `iVRPro_1.0.dll`; the worlds' documents.
- **How it was checked:** every hot spot of the five scenes was clicked with
  `reluva-tool ishell play`, and the first world walked by eye.
- **Tests:** `ishell.unit.panorama`, `ishell.unit.runtime`.

## Open questions

- How fast QuickTime turns the view for a drag, and how long a swing takes:
  a recording would tell.
- Which pointers QuickTime shows over a scene and while dragging.

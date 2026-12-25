# Pictures whose pixels weren't square

## What it is

A DOS game's 320x200 filled a 4:3 monitor, so its pixels were a fifth taller
than wide. Shown with square ones, it looks squat. An engine tells the
window the screen's shape with `System::setScreenShape`
(`src/common/system.h`); `src/common/screen_shape.h` works out the size.

## What Reluva supports

- Any shape, for a game's 2D picture. 0, 0 is square pixels, which each game
  starts with.
- The mouse is still given in the game's own pixels, and the game's own
  pointer is stretched as the picture is.

Not for 3D pictures, which are drawn at whatever size the window needs, nor
for the engines' data viewers. The player has no setting for it.

## How it works

An engine calls `setScreenShape(4, 3)` before `initGraphics(320, 200, ...)`:

- **The size:** one side is kept and the other made longer, never shorter,
  so no row or column is lost. 320x200 becomes 320x240, and 640x200 becomes
  640x480.
- **The window:** that size is what's scaled into it, and what the player's
  window sizes are multiples of.
- **Sharp pixels:** a row of 320x200 is a whole number of the window's rows
  only at 5 times its size and multiples of that. In between, a row's edge is
  blended, so that all look as tall as each other. With **Whole Multiples
  Only**, the columns are whole.

## Sources and checks

- **Where the facts come from:** Wikipedia's
  [Color Graphics Adapter](https://en.wikipedia.org/wiki/Color_Graphics_Adapter),
  read December 2026, gives 1:1.2 for the pixels of the text mode of the same
  320x200. That the graphics mode's are the same is *(inferred)*, as it
  filled the same screen.
- **How it was checked:** `common.unit.sdl_window` shows a picture in a real
  window of SDL's, without a screen, and measures it; and sends it the mouse.
  `common.unit.dos` has the sizes. By eye: a circle in the testbed is round.
- **Confidence:** published unless marked.

## Used by

- The testbed: D for its DOS screen (`reluva-viewer testbed`).
- No engine yet. Wheel of Fortune's will
  ([screen.md](../../engines/wof/systems/screen.md#colours)).

# The Crystal Key: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The runtime.** How documents, events, clocks and commands work
  ([systems/](systems/)). The recording shows the game going as Reluva's
  does wherever the two were compared, but not every rule.

## Seen running, not traced in the code

- **Turning the view, and the pointers over it.** Measured from the
  recording, on the recording's computer. What QuickTime works them out
  from wasn't looked for
  ([panorama.md](systems/panorama.md#dragging)).

## Inferred

- **Regions cut off pictures** only where an element is `Clipping`
  ([drawing.md](systems/drawing.md#order)). The third world's locks look
  right this way.
- **Text is compared by case**
  ([commands.md](systems/commands.md#conditions-and-loops)).

## Guessed

- **How fast the view zooms** with Shift and Ctrl. A recording of it would
  settle it ([panorama.md](systems/panorama.md#in-reluva)).
- **How often a held element is told** the pointer rests: every 30 ms. The
  solar panels' joystick turns at this rate
  ([runtime.md](systems/runtime.md)).
- **Moving pointers' speed** ([cursors.md](formats/cursors.md#in-reluva)).

## Settled

By the recording ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources)):

- **Films' colours** are BT.601's, luma 16 to 235: a frame of the intro
  has the same colours, each range of them within 8 of 255
  ([svq1.md](../../../../common/video/svq1.md#colour)).
- **The tilt's limits** hold the view's edges
  ([panorama.md](systems/panorama.md#the-view)).
- **A lit button's shape** on the ship's keypad is the button's, with its
  round corners ([drawing.md](systems/drawing.md#elements)).

# LEGO Loco: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

- **A frame set's delay counts the game's 28 ms timer ticks, and its
  restart delay seconds:** the viewer plays frame sets so. It rests on
  the timer, the main loop and the stepper (`0x405c40`); timing an
  animation in the original would settle it
  ([systems/drawing.md](systems/drawing.md#animation)).

## Seen running, not traced in the code

- **Timers on the clock's ticks:** Reluva gives `WM_TIMER` at the first
  tick of a 64 Hz clock after it's due, as Windows NT and XP do. A
  trace of the original's messages on Windows would settle it
  ([systems/drawing.md](systems/drawing.md#animation)).

## Inferred

- **Playing the original on Windows by DirectPlay 4's own protocol:**
  joining, players, messages and the reliable protocol, as Microsoft
  publishes them, with the readings taken where the specification
  leaves room; checked only between copies of Reluva. A game against
  the original on Windows would settle it
  ([common/x86/dplay.md](../../common/x86/dplay.md#directplay-4s-own-protocol-the-originals-games)).

- **A square is 16 pixels, and a piece's picture stands on the bottom of
  its squares:** the viewer draws boards so; it rests on the pieces'
  grids and pictures and on the boards coming out whole. A screenshot
  of the original's board would settle it
  ([systems/drawing.md](systems/drawing.md)).

## Guessed

- **A board naming no backdrop has `backdrop.bmp`:** the viewer draws it
  so ([systems/data-viewer.md](systems/data-viewer.md)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- November 2026, by three more published recordings of the original
  (1280 by 1024, a recent machine): the station master's face changes
  on nearly every frame of a 30-frame video, at least 28 times a
  second, so the first recording's 21 was its machine's; Reluva's 29
  stands ([systems/drawing.md](systems/drawing.md#animation)).

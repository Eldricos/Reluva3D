# LEGO Loco: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

None now.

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
  ([common/x86/dplay4.md](../../common/x86/dplay4.md#directplay-4s-own-protocol-the-originals-games)).

## Guessed

None now.

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- December 2026, by the game's code: a board naming no backdrop, or
  one not found, gets `backdrop\backdrop` (resource 1024, `0x429ef0`,
  `0x42a095`), as the viewer guessed; it now falls back so for a
  missing one too ([systems/data-viewer.md](systems/data-viewer.md)).
- November 2026, by three more published recordings of the original
  (1280 by 1024, a recent machine): the station master's face changes
  on nearly every frame of a 30-frame video, at least 28 times a
  second, so the first recording's 21 was its machine's; Reluva's 29
  stands ([systems/drawing.md](systems/drawing.md#animation)).
- November 2026, by the game's own drawing of its first layout (in
  Reluva, which recordings at 1024 by 768 and 1280 by 1024 show alike):
  a square is 16 pixels, but a piece's picture hangs from its square
  rather than standing on its footprint, and shows its saved frame set,
  split sets with their upper frame; the viewer now draws boards so,
  98.9% of the board's pixels the same, the rest the game's moving
  things and the Toybox ([systems/drawing.md](systems/drawing.md)).
- November 2026, by timing a gasometer and a hospital in a recording
  of the original: a frame set's delay counts 28 ms ticks (900 of them
  25.25 to 25.75 seconds) and its restart delay whole seconds (the
  hospital's every 32.0 seconds)
  ([systems/drawing.md](systems/drawing.md#animation)).

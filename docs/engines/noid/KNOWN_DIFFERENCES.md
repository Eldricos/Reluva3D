# Avoid the Noid: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Effects and laughs play at one speed,** 16,576 bits a second, which the
  game aims for on any PC. It really plays them up to a sixth faster on a
  fast one: in DOSBox, at 16,800 set to 1,500 cycles and 18,900 at 9,000
  ([sounds.md](formats/sounds.md#behaviour)).
- **Fades and waits last the same on every PC:** as long as in DOSBox at
  3,000 cycles, where the game's own milliseconds come out true. On a
  faster PC the original's waits run short, and its fades are a quarter
  slower
  ([screens.md](systems/screens.md#time)).
- **The EGA, the CGA or the Hercules, and the AdLib or the speaker, are
  settings,** where the original looks for the cards, or goes by its command
  line. The rest of that command line isn't offered. Most of it starts the game with some of the sound off, which the
  keys do too ([sound.md](systems/sound.md#the-keys)).
- **The joystick needs no question and no setting up,** and can't be turned
  off with Ctrl-J. A controller's middle and ends are known, or set in the
  launcher's controller profiles ([controls.md](systems/controls.md)).
- **The keys work beside the joystick.** In the original, a joystick in its
  middle holds the player still, whatever the keys do. In Reluva, it only
  stops a player it set going.
- **A quick press of a joystick's button counts.** The original looks at the
  buttons once a frame, and misses one pressed and let go in between.
- **Shift, Ctrl or Alt with a key** makes it another key, as Game Controls
  has it: Shift-R does nothing, where the original takes it for R.
- **The game's cheats are developer settings,** and only the four that help
  to study it ([controls.md](systems/controls.md#cheats)). Esc still stops
  the game with them on.
- **Loading takes no time.** The original shows the title while it starts,
  and stops for up to a few seconds after the fade to each floor.
- **Alt-X goes back to the launcher,** where the original goes back to DOS.
- **The keypad's digits always type the access code.** In the original they
  only do with Num Lock on *(inferred)*
  ([screens.md](systems/screens.md#typing-the-access-code)).

## Bugs fixed

- **A rocket and a player at the very left** (at -3 to -1): the original
  looks for where they meet in the wrong place in the screen's memory, and
  leaves black there. Reluva looks where they are
  (`06d2:0a5a`; [noids.md](systems/noids.md#rockets)).
- **A rocket and a player partly off the right side:** the original counts
  on into the next row's left, and so does Reluva; but the original also
  leaves that part of the screen black, or white with a CGA, until something
  is drawn there.

- **The status bar after a box, with a Hercules:** the original shows it
  again as it was when the floor began, and then draws only the figures that
  change, so the time reads 30:49 at 29:49 until the minute is over
  (`0069:1b7c`, `07b5:0877`). Reluva keeps it right.

## Not yet as the original

- **Two monitors at once aren't offered** (`DUAL` on the original's command
  line), with the CGA's picture on one and the Hercules's on the other.

Nothing else is known. What's left to check is in [PLAN.md](PLAN.md).

## Additions outside the game

- **Game Controls** changes any key, and puts it on a mouse button or
  controller too.
- **Manual Pause** stops the sound and the clock with the game, at any time.
- **Verify Game Files** names every damaged file at once. The original
  stops at the first as it loads it, and can't tell for the four files
  without a checksum.

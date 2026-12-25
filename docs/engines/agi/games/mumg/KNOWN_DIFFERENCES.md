# Mixed-Up Mother Goose: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No original disk.** The original's loader, `sierra.com`, asks for it
  before the game starts. Reluva doesn't run the loader.
- **Every volume in one folder.** The original asks for another disk when a
  resource isn't where it should be. Reluva has them all together, and
  takes it for a damaged file
  ([resources.md](formats/resources.md#behaviour)).

- **The letters.** The original's are the computer's own, from its BIOS.
  Reluva has letters of its own in the same cells
  ([cell-font.md](../../../../common/graphics/cell-font.md)).
- **A message too long for its window** is cut to 19 lines. The original
  shows one of its own that says so. This game has none.
- **The text screen,** which only the help uses, has the game's own letters
  and stays still. On an EGA the original's are of the computer's text mode,
  taller, and blink ([text.md](systems/text.md#the-text-screen)).
- **The Fastest speed** is 20 cycles a second, the same as Fast. The
  original's is as fast as the computer
  ([scripts.md](systems/scripts.md#time)).
- **Two arrow keys together** walk slantwise. In the original the last one
  pressed counts, and slantwise is on the number pad alone, which works here
  too ([input.md](systems/input.md#in-reluva)).
- **A quick tap on an arrow** always moves the child, or the choice of one,
  by a cycle. In the original it can be lost, or go on after it's over
  ([input.md](systems/input.md#the-queue)).
- **The computer is the player's choice:** a Tandy 1000 or a PC, for their
  sound, both with an EGA's display. The original looks for itself, and has
  a PCjr too ([sound.md](systems/sound.md#which-computer)).
- **The Joystick item and *Ctrl+J*, and *Ctrl+R*,** do nothing. Controllers
  need no setting up, and there's one display.
- **A figure with no place to be** on the whole picture stops the game with
  a message. The original looks for one for ever. None in this game is known
  to.
- **With nothing saved,** the game goes straight to the name of a new child.
  The original shows a list with no names, where *Enter* chooses what isn't
  there ([saving.md](systems/saving.md#the-list)).
- **A saved game that is damaged,** or can't be written, is told of in words
  of Reluva's own, and the game goes on. The original quits at a damaged one.
- **The interpreter's own messages** are Reluva's when its `agidata.ovl`
  isn't in the folder ([saving.md](systems/saving.md#in-reluva)).
- **A game that gives no name for its saves** is stopped with a message.
  This one gives it.

## Bugs fixed

- **A game saved again in the room it was loaded in** may lack what was
  loaded or added to the picture since: the original's list of it isn't
  added to until the next room *(from the code)*. Reluva's is
  ([saving.md](systems/saving.md#loading)).

None of these shows in this game:

- **A fill with many corners** stops the original with "Stack blown."
  ([drawing.md](systems/drawing.md#in-reluva)).
- **A `%` kept with `\`** can still be taken for a code
  ([text.md](systems/text.md#in-reluva)).
- **A line broken at a space of the line before it** gives a window of the
  wrong size ([text.md](systems/text.md#in-reluva)).
- **More loaded and drawn in a room than `script.size` allows** stops the
  original. Reluva has no limit.

## Not yet as the original

- **The picture is a little flat.** A monitor of 1987 showed its 320 by 200
  dots on a screen of 4 by 3, so each was a fifth taller than wide. Reluva
  shows them square, as it does in every game.

## Additions outside the game

- **Its keys can be changed**, and a controller used, in *Game Controls*
  ([input.md](systems/input.md#in-reluva)).
- **Continue Game**, in the launcher, goes straight to a saved game
  ([saving.md](systems/saving.md#in-reluva)).
- **Pausing**, with *Pause/Break* or when its window isn't the one in use.
- **Playing from a list of keys**, with `reluva-tool agi play`.
- **Checking the game's files**, with *Verify Game Files* in the launcher
  and with `reluva-tool agi check`.
- **Looking into its files**, with `reluva-tool agi`
  and in `reluva-viewer`
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).

# The Haunting of Majesty Manor: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **How to use a function** isn't logged when a script calls it wrongly,
  only that it did. The program's lines for that are its own writing. So
  is its report beside an error in a script's text; the line number is
  logged.
- **Functions within one another** stop at 500 deep, and are logged. The
  original crashes.
- **Files written by scripts** go to a folder of Reluva's.
- **The window:** the game always shows itself at 1024 x 768, which
  Reluva fits to the window. Its keys for a screenshot and the whole
  screen are Reluva's own.
- **Web pages** that a script asks for aren't opened.
- **A song** begins a moment after it's asked for, and the game goes on.
  The original stops for up to a second to decode it.
- **How loud a volume is** comes from ten points of the original's table,
  within about a decibel but for the lowest volumes
  ([sound.md](systems/sound.md#in-reluva)).
- **More than 16 sounds at once** are all played. The original drops one.
  The game never has so many.

## Bugs fixed

- **Text joined in a `for` whose value no one uses** makes the original's
  compiler lose count, and every jump after it goes to the wrong place.
  Reluva's doesn't. No script of the game is text with this.
- **Tagged text outside a function** (`return 'x';`) makes a compiled file
  that the original can't read back.
- **`isFile` after `fileDelete`** still says that the file is there in the
  original.
- **`deleteVariables`** misses some that match in the original.
- **Some scripts crash the original,** such as one with an object whose
  `superClass` is a class of the program. Reluva goes on.

## Not yet as the original

- **Letters that the game's fonts haven't got** are its nearest font's
  ([uft.md](formats/uft.md#open-questions)). The original has Windows draw
  them.
- **Some looks of controls that the game doesn't show**
  ([interface.md](systems/interface.md#open-questions)).
- **`isActive`** says that a control is active until it's told otherwise. In
  the original many kinds say that they aren't, though nothing shows it.
- **Objects' numbers** aren't the same, as the program makes some of its
  own first.
- **How a name is spelled** when a script asks for it: the program uses the
  spelling it saw first, its own names included, so `Cls` comes back as
  `cls`. Reluva knows the scripts', the pictures', and of the program's own
  only the two that are on the player's list (`top`, `level`).
- **A particle effect that isn't declared inside its scene** isn't shown by
  the original until its file is loaded again. Reluva shows it. The game's
  are all inside.
- **A sprite put back into a scene** can't be clicked in the original until
  it's moved. In Reluva it can. The game doesn't do this in its rooms.
- **`getArea`** follows `setSizeX` and `setSizeY` only from the next frame
  on in the original, and is 0 or senseless for a sprite in no scene.
- **Particle effects of other kinds** than the game's
  ([eff.md](formats/eff.md#in-reluva)) are logged, and shown without what
  isn't supported.
- **The order of an object's own fields** when they're listed: Reluva's is
  the order they were set in.
- **Functions of the program that the game doesn't use** aren't there:
  `nextToken`, `compile`, `getRealTime`, an object's `save` and `dump`, and
  others. A script that calls one logs it.

## Additions outside the game

[Each is explained](systems/startup.md#in-reluva) with the rest of what
the launcher offers:

- **A controller,** or any key, can move the pointer and click.
- **Continue Game** goes straight to a saved investigator's day.
- **Pause/Break** stops the game, and a limit can be set to its frame rate.

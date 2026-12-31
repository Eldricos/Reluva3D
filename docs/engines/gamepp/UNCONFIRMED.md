# Game++: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **Of two files with one path in the archives, the first is used**
  ([formats/rpk.md](formats/rpk.md)). The game's own archives have none.
- **How the music goes round its loops**, and the fade as it does
  ([iMUSE](../../common/audio/imuse.md)). The hosted game's sound, kept
  while its main menu plays on, would show it.

## Seen running, not traced in the code

None yet.

## Inferred

- **Every install has the speech.** Reluva takes a folder for an install
  only with `Voice Lines.rpk`, on the ground that setup's two sizes, 456
  and 565 MB, differ by what the music takes
  ([systems/game-files.md](systems/game-files.md)). A minimum install
  seen would settle it.
- **An install has all of the music or none.** *Missing Content* looks for
  the main menu's alone. The same install would settle it.

- **What's seen through in a texture** goes by its material's second
  number ([formats/rto.md](formats/rto.md)); a frame of the hosted game
  beside the viewer's would settle it.
- **What a landscape's numbers mean** ([formats/maps.md](formats/maps.md)):
  they agree with the heights, but the program's use of them hasn't been
  traced.
- **A script's line switched off does nothing**
  ([formats/code-bin.md](formats/code-bin.md)). The log of the hosted
  game's calls could show it.

## Guessed

- **The data viewer plays animations at 30 frames a second**
  ([formats/rta.md](formats/rta.md)). The hosted game's frames of a walk
  would tell.

## Settled

None yet.

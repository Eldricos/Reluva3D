# Game++: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **Of two files with one path in the archives, the first is used**
  ([formats/rpk.md](formats/rpk.md)). The game's own archives have none.
- **How the music goes round its loops**, and the fade as it does
  ([iMUSE](../../common/audio/imuse.md)). The hosted game's sound, kept
  while its main menu plays on, would show it, and how one piece makes
  way for another ([systems/music.md](systems/music.md)).
- **Turrets, units that fly, groups' places and jamming**
  ([systems/movement.md](systems/movement.md),
  [systems/units.md](systems/units.md)). The first tutorial has none, or
  doesn't show them enough; a later mission in the hosted game would.
- **A unit can circle a building** that its next place to go lies in
  ([systems/movement.md](systems/movement.md)). One walker did, round a
  tower in the third tutorial. The code followed says so; whether the
  original's does would show in its own third tutorial.
- **The cut scenes' sound**, how loud it is and that it keeps to the picture
  ([systems/cut-scenes.md](systems/cut-scenes.md)): nobody has listened to
  one in the game.
- **Games between players** ([systems/multiplayer.md](systems/multiplayer.md)):
  two copies of the original haven't been seen playing. Two hosted ones,
  on a network of their own, would show when an order is done, and what
  the others see when one goes.
- **What only the 1.1 program does** ([systems/game-files.md](systems/game-files.md#the-11-update)).
  Reluva runs 1.1's scripts by what was worked out on 1.0's program.
- **What the scripts' operators do past the front end's.** They follow the
  program's code ([systems/scripts.md](systems/scripts.md)), but only
  those the menus use were seen to give what the hosted game shows. A
  mission's log beside Reluva's would show the rest.

## Seen running, not traced in the code

- **What a script's object no longer names is taken off the screen**
  ([systems/scene.md](systems/scene.md#what-goes-with-its-object)). The
  menus look right for it; where the program does it wasn't found.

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

- **How a point light falls off** ([systems/scene.md](systems/scene.md#lights)):
  by what the original gives Direct3D for its own.

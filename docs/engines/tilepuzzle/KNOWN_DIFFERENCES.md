# Tile Puzzle: known differences from the original

The engine has no original: its rules are its own, on
[rules.md](systems/rules.md). This page holds what it leaves out.

## By choice

- **It isn't Paganitzu or Chip's Challenge.** It reads neither game's files,
  and its tiles don't follow either's rules.
- **A level is never random.** The same moves always end the same way, so
  that a level can carry a solution that proves it can be beaten.
- **The editor writes into the game's folder,** not into Reluva's saves: the
  folder is what a designer keeps and gives to others. Only a player's
  progress and the games they left are kept with the saves.

## Bugs fixed

None: there's no original to have them.

## Not yet as the original

What the engine doesn't do yet:

- A game can bring its own pictures for the tiles, but not new kinds of tile
  or creature, nor its own colours: all it draws is in the 16 of
  [the palette](formats/tiles.md#the-palette).
- A level has one game left in it at a time: leaving it again takes the place of
  the one before.
- On the map of a level too large for whole tiles, the
  [symbols](systems/rules.md#symbols) can't be told from one another.

## Additions outside the game

- `reluva-tool tilepuzzle` makes a game, packs one into a file, checks its levels, searches for a
  solution, draws levels as pictures, and writes out the engine's pictures and
  sounds
  ([editor.md](systems/editor.md#in-reluva)).

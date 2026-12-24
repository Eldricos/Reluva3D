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
  progress is kept with the saves.

## Bugs fixed

None: there's no original to have them.

## Not yet as the original

What the engine doesn't do yet:

- There's no music, and a game can't bring its own sounds.
- A game can bring its own pictures for the tiles, but not new kinds of tile
  or creature, nor its own colours: all it draws is in the 16 of
  [the palette](formats/tiles.md#the-palette).
- All of a level's switches and plates work all of its gates, and all its
  signs say the same hint.
- There's no saving in the middle of a level.
- A new game's folder is made with `reluva-tool`, not from the launcher.

## Additions outside the game

- `reluva-tool tilepuzzle` makes a game, checks its levels, searches for a
  solution and draws levels as pictures
  ([editor.md](systems/editor.md#in-reluva)).

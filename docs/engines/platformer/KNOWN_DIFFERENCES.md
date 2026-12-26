# Platformer: known differences from the original

The engine is Reluva's own, so there is no original game to differ from.
This page says instead what it doesn't do yet, what it does on purpose
unlike the games of its genre, and what it adds around a game. What
hasn't been checked by a person playing goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Its own design throughout.** Its rules, art, sounds and music are
  new, not taken from any game of the genre ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources)).
- **A game is plain text files.** Levels, settings and saved games are
  text, to be read and changed by hand or kept in version control, not
  packed binary files ([lvl.md](formats/lvl.md)). The editor writes back
  the keys and sections it doesn't know, but not comments
  ([lvl.md](formats/lvl.md#other-sections)).
- **Saving anywhere.** A saved game keeps where the player was on the
  map, or in a level the whole level as it was, its checkpoint with it,
  and goes on from there. A level changed in the editor since it was
  saved starts again, with what the player had when they came in
  ([sav.md](formats/sav.md#level-state)).
- **A checkpoint keeps the level as it was.** Losing a life after
  touching one goes back to the level as it was then, with one life fewer,
  not to the level's start ([objects.md](systems/objects.md#the-player)).
  The player comes back blinking, out of reach of enemies, darts and beams
  for a second and a half, so that what was beside the checkpoint can't
  take every life ([physics.md](systems/physics.md#hazards)).
- **A level's points count once it's finished.** Losing a life takes the
  score back to what it was as the level began, or for Try Again, as its
  checkpoint was touched; a game over has the score the last level began
  with ([front-end.md](systems/front-end.md#losing-a-life)).
- **No score is a high score.** A game ended with a score of 0 doesn't
  go in the table ([front-end.md](systems/front-end.md#high-scores)).
- **A helped game has no high score.** Options' Lives Never Run Out keeps
  the game going when its last life is lost, and keeps that game's score
  out of the table, saying so at its end; Game Speed slows the whole game
  evenly, and changes no score
  ([front-end.md](systems/front-end.md#options)).

- **A wider screen, if wanted.** The genre's games were 320 x 200; the
  launcher's Screen Shape also offers 16:9 at the same height, which
  shows more of a level at the sides
  ([front-end.md](systems/front-end.md#screen-shape)).

## Bugs fixed

Not applicable: there is no original.

## Not yet as the original

- **No scripted cut scenes.** The story and ending are pages of text
  and still pictures, turned by the player; nothing in them moves
  ([front-end.md](systems/front-end.md#the-story-and-the-ending)).
- **A game's own enemies are made of the engine's parts.** A game makes
  enemy types of its own from the seven kinds' ways of moving and their
  numbers, shooting, stunning and looks; it can't add behaviour none of
  them has (climbing walls, swimming, a path of its own, splitting,
  carrying the player), move one way at one time and another at another,
  nor give one a sound of its own
  ([objects.md](systems/objects.md#a-games-own-enemies)).
- **Springs and water are the player's only.** Enemies walk over a
  spring and move in water as in air; conveyors carry them
  ([physics.md](systems/physics.md#water)).
- **Only a flat top breaks under the pogo stick.** A breakable slope is
  broken by shots alone ([physics.md](systems/physics.md#the-pogo-stick)).
- **One player only;** no two-player mode.
- **The editor draws pixels, not whole pictures.** Its Pixels panel draws
  one tile or sprite frame at a time with a pencil, a fill and a picker,
  and turns it round; it has no lines, shapes, copying between tiles,
  see-through colours but clear, nor more tiles added to `tiles.png`:
  those are for another program
  ([editor.md](systems/editor.md#the-pixels-panel)).
- **The game's texts are typed, not word-processed.** The editor's box
  for `story.txt`, `ending.txt` and `readme.txt` has no selecting,
  copying, pasting or finding, and runs a long line on at 74 characters,
  not at a word; the preview under it wraps as the game does
  ([editor.md](systems/editor.md#the-games-texts)).
- **Tile groups pick by the group alone.** A rule asks whether each
  neighbour is the group's or not, never which tile it is: the sample's
  levels have dirt under a pole's base where its grass group puts grass
  ([editor.md](systems/editor.md#tile-groups)).
- **A tracker module is played through before it plays.** It's turned
  into sound whole as it starts, which takes a moment for a long one, and
  at most five minutes of it; it isn't played as it goes
  ([sound.md](systems/sound.md#music)).
- **The engine's own demo player is simple.** It runs right, jumping and
  shooting at what's ahead; a game shows itself better with demos of its
  own ([front-end.md](systems/front-end.md#demos)).

## Additions outside the game

- **The level editor** in the engine, with trying any level at once
  ([editor.md](systems/editor.md)). Its Reach leaves the level's objects
  out (springs, platforms, enemies), and its backdrop is drawn for one
  screen the size of the view, its camera at the view's top left: a
  layer slower than the tiles is where play has it for a screen there,
  and drifts from that across the view
  ([editor.md](systems/editor.md#seeing-the-level)).
- **`reluva-tool platformer` commands:** making a new game, writing out
  the engine's art, checking a game and drawing a level to a picture
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
- **The launcher's Game Controls, Continue Game, pause and frame cap**
  work as for any game of Reluva's, and its Music Instruments plays the
  music on a SoundFont or DLS file ([sound.md](systems/sound.md)).

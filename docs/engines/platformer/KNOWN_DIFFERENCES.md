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
  the keys and sections it doesn't know, and keeps the comments with the
  lines they come before, but lays out the blank lines its own way
  ([editor.md](systems/editor.md#comments)).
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

- **The engine's words in other languages.** A game's `lang/<code>.txt`
  translates the menus, windows and messages, or changes the English,
  chosen in Options ([lang.md](formats/lang.md)). The game's own words
  are its own, and the level editor, the launcher's saved-game list and
  the names of keys and buttons stay English. The engine carries no
  translation of its own yet. Its font has the Latin alphabet with
  Western European accents only: other letters are drawn without their
  accents, or as `?`, which Check reports.
- **A wider screen, if wanted.** The genre's games were 320 x 200; the
  launcher's Screen Shape also offers 16:9 at the same height, which
  shows more of a level at the sides
  ([front-end.md](systems/front-end.md#screen-shape)).

## Bugs fixed

Not applicable: there is no original.

## Not yet as the original

- **Cut scenes are simple.** A page of the story or the ending can move
  ([front-end.md](systems/front-end.md#the-story-and-the-ending)): its
  picture slide in or pan, sprites of the game's art move along straight
  lines, its text be typed, a sound and music start, the page turn
  itself. There's no more to it: no paths but straight lines, no easing,
  no fading between pages, no sprite drawn bigger, nothing the player
  does but skip it or turn the page, and no scene between levels.
- **Weather and darkness are drawn, not played.** Rain, snow, leaves
  and dust, and a dark level's lights ([lvl.md](formats/lvl.md#effects)),
  change nothing in the play: rain doesn't wet, wind doesn't push, the
  dark hides nothing from the enemies, and the player can't carry a
  light: only a platform's Lamp moves
  ([objects.md](systems/objects.md#effects)).
- **A game's own enemies are made of the engine's parts.** A game makes
  enemy types of its own from the seven kinds' ways of moving and their
  numbers, shooting, stunning and looks; it can't add behaviour none of
  them has (climbing walls, swimming, a path of its own, splitting,
  carrying the player), move one way at one time and another at another,
  nor give one a sound of its own
  ([objects.md](systems/objects.md#a-games-own-enemies)).
- **Two players play together, not against each other or in turns.**
  A two-player game is co-operative, on one screen with one view, the
  score, lives and key gems shared, and one walker on the map
  ([front-end.md](systems/front-end.md#two-players)). There's no split
  screen, no turns taken with one set of controls, no more than two, no
  players pushing or standing on each other, and no two-player demo or
  try in the editor: the editor's Try (F5) and demos are one player's.
- **The editor draws pixels, not whole pictures.** Its Pixels panel draws
  one tile or sprite frame at a time, with a pencil, a fill, a picker,
  lines, boxes and ellipses, a selection copied, pasted, flipped and
  turned, and rows of tiles added to `tiles.png`. It has no layers, no
  zoom to choose, no brushes wider than a pixel, no curves but ellipses,
  no dragging a selection to move it, no pictures brought in from other
  programs, no new frames but the engine's and the enemy types', and no
  colours half see-through, which the game doesn't draw: those are for
  another program
  ([editor.md](systems/editor.md#the-pixels-panel)).
- **The game's texts are typed, not word-processed.** The editor's box
  for `story.txt`, `ending.txt` and `readme.txt`, like a sign's, selects,
  copies, pastes, finds and breaks its lines at words, but has no
  replacing, no finding by whole word or case, no dragging of a
  selection, and no styles; the preview under it shows the text as the
  game does ([editor.md](systems/editor.md#typing)).
- **Tile groups look one tile round.** A rule asks of the eight places
  next to a place, whether each is the group's, a tile, another group's,
  solid or empty; never of a place two away, nor the other plane
  ([editor.md](systems/editor.md#tile-groups)).
- **A teleporter goes only within its level.** One in a level takes the
  player to another of the same level, not to a place in another level:
  an exit's Leads To and Arrive At do that, finishing the level, with
  the tally and the level's points counted
  ([objects.md](systems/objects.md#teleporters-in-a-level)).
- **Three abilities, and no doors for them.** What a game can make
  something found is swimming, the pogo stick and shooting; not climbing
  poles, grabbing ledges, a higher jump or anything else, and none is
  ever lost again. A level has no door that opens for one: deep water, a
  wall only a bounce clears and a switch only a shot reaches are such
  doors already, and a map's gates do the rest
  ([objects.md](systems/objects.md#abilities)).
- **A map's wanderers send back, and don't harm.** Met, one without a
  level sends the player back to the last entrance stood on; the map has
  no lives to lose. Each starts at its own tile again whenever the map is
  shown, as gates are worked out afresh, and only a game saved on the map
  keeps where they were; a wanderer follows the map's tiles and arrows,
  not the player ([objects.md](systems/objects.md#wanderers-and-blockers)).
- **Only a named light is switched, and the dark is the whole level's.**
  A light is switched off and on only once it has a Name, and a platform's
  lamp is always lit; a darkness switched off lights the whole level, not
  a room of it, which lights do ([objects.md](systems/objects.md#effects)).
- **The engine's own demo player looks only a little ahead.** It tries
  moves with the game's own physics for a second or two and heads for the
  exit, or a key or a switch for a door in the way; it doesn't find its way
  through a maze, and gives up there. A game shows itself better with demos
  of its own ([front-end.md](systems/front-end.md#demos)).
- **Episodes share all but their levels and a few settings.** An
  episode has its own folder of levels, first level, lives, shots, goal
  items, abilities, map music, story, ending, picture and blurb; its
  tiles, sprites, sounds, title, player, view, difficulties and enemy
  types are the game's, and one is unlocked only by another finished,
  not by a score or several. Nothing is carried from one episode into
  the next: each is begun afresh from New Game. A saved game goes on in
  its episode even if that episode is locked again. The editor's Texts
  panel edits `story.txt` and `ending.txt`, not an episode's own story
  and ending, which are typed in another program, and an episode's
  abilities are set in game.ini, not on the Episodes page
  ([game-ini.md](formats/game-ini.md#episodes)).
- **Ladders, wall clinging, crates and ropes are simple.** Enemies don't
  climb ladders or vines, nor cling, push crates or swing
  ([physics.md](systems/physics.md#ladders-and-vines)). A player clings
  only to a wall of tiles, not a crusher, crate or platform, and never
  shoots clinging or on a rope. A crate is pushed one at a time, never a
  row; it isn't pushed into a player or enemy, is never pulled, floats
  on no water and is thrown by no spring; a crusher breaks it rather
  than being stopped by it. A rope is swung only by those on it, passes
  through walls when no one holds it, and hangs only from a tile, not
  a platform ([objects.md](systems/objects.md#crates-and-ropes)).

## Additions outside the game

- **The level editor** in the engine, with trying any level at once
  ([editor.md](systems/editor.md)). Its Reach plays the level's objects
  from where they start, as if the level had just begun with the player
  at the mouse, not where play will have moved them by then, and its backdrop is
  play's for the game's screen in the middle of the view, carried on
  from there over the rest of it, so that away from the middle a layer
  slower or faster than the tiles is further from where play has it
  for a screen there
  ([editor.md](systems/editor.md#the-backdrop)). Its stamps, pieces of
  levels kept in the game's `stamps/` to paste again, are the editor's
  alone ([stamp.md](formats/stamp.md)).
- **`reluva-tool platformer` commands:** making a new game, writing out
  the engine's art and its words to translate, checking a game and
  drawing a level to a picture
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
- **The launcher's Game Controls, Continue Game, pause and frame cap**
  work as for any game of Reluva's, and its Music Instruments plays the
  music on a SoundFont or DLS file ([sound.md](systems/sound.md)).

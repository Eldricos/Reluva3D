# The Tile Puzzle engine

An engine of Reluva's own for making and playing tile puzzle games, with a
level editor in it. It isn't worked out from an old game, and runs none: it
takes its look from the 16-colour DOS puzzle games of the early 1990s, such
as Paganitzu, and its large scrolling levels from games such as Chip's
Challenge. Its rules, pictures, sounds and levels were made for it. Engine id
`tilepuzzle`, in `src/engines/tilepuzzle/`.

## Games

Any folder with a [`game.pack`](formats/pack.md) is a game. They share one
game id, and each is listed under the title its own file gives.

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| The Sunken Temple | `tilepuzzle` | The starter game, in `src/engines/tilepuzzle/starter/` | Reluva | Any | Playable: twenty-seven levels in four chapters, each with a solution that is checked, a hub to walk to them through, and a story |
| Your own | `tilepuzzle` | You | Reluva | Any | |

## Where it stands

The game plays from its title to its last level: walking, boulders, keys and
doors, water, fire, ice and its corners, rollers, gates, gem gates, dark
levels, treasures, fire jets, traps, goal squares for boulders, a thief,
levers, water pipes, beams of light and mirrors, mines, teleporters, things to
wear, crumbling floors, dirt, hidden walls, thin walls, powder kegs, burrows,
boulder makers, spears, signs, time limits and seven creatures, with music and sound
effects, chapters that open as one plays, stories, going back a move at a time
or a number of lives, medals for few moves, and replays and a ghost of the
best run, a map of the whole level, going on with a level that was left, and a
hub to walk to the levels through. The editor draws, tests and saves levels of
up to 128 by 128 cells, says what's wrong with them, writes the stories and
draws the game's pictures. What it doesn't do yet is in
[KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-yet-as-the-original).

## Using it

**To play the starter game,** use *Create Game...* in the launcher and pick
*The Sunken Temple* under *Start From*: it makes a copy of the game, which is
built into Reluva. The copy is yours: its editor changes nothing but its own
files.

**To make a game,** use *Create Game...* in the launcher, start the new game,
and pick *Level Editor* on its title screen.
`reluva-tool tilepuzzle new <folder> "My Game"` makes one too, to be added in
the launcher the same way.

**To send a game to someone,** press F3 in the editor, then P: that puts it all
into one `.tilepuzzle` file, which they open with *Open Game File...* in the
launcher ([editor.md](systems/editor.md#sending-a-game-to-someone)).

How the editor works is in [editor.md](systems/editor.md), what every tile
does in [rules.md](systems/rules.md). To draw your own pictures, press F9 in
the editor ([tiles.md](formats/tiles.md)); for music and sounds of your own,
[sounds.md](formats/sounds.md); for stories, [story.md](formats/story.md).

| Control | Keyboard | Controller |
|---|---|---|
| Move | Arrows, or W A S D | D-pad or left stick |
| Select | Enter or Space | Bottom button |
| Rewind | Backspace or Z | Left shoulder button |
| Map of the level | M or Tab | Back |
| Restart the level | R | Top button |
| Menu or back | Escape | Start |

They can be changed under *Game Controls* in the launcher. The editor's
keys and the mouse are fixed.

The symbols on what goes by its colour
([rules.md](systems/rules.md#symbols)) are turned off with *Colour Symbols* in
the launcher's settings for the game. *Game Speed*, there
too, slows levels down ([play.md](systems/play.md#the-speed)).

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/pack.md](formats/pack.md) | `game.pack`, a game's list of levels and chapters, and its hub; a game in one file |
| [formats/level.md](formats/level.md) | A level's file |
| [formats/story.md](formats/story.md) | A story told before or after a level, or at the end |
| [formats/tiles.md](formats/tiles.md) | `tiles.png`, a game's own pictures |
| [formats/sounds.md](formats/sounds.md) | A game's music, and sounds of its own |
| [systems/rules.md](systems/rules.md) | What every tile, thing and creature does, and when |
| [systems/play.md](systems/play.md) | Playing: chapters, the hub, stories, going back a move, lives, the map, leaving and coming back, medals, the best run and what's kept |
| [systems/editor.md](systems/editor.md) | The level editor, its tools and checks |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | What it doesn't do yet |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been tried yet |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | Where its ideas came from |

## Code

| Path | What |
|---|---|
| `tilepuzzle.cpp` | The `MetaEngine`, and the `Engine`: the loop that runs the screens |
| `game/` | The rules (`world.h`), the tiles (`tiles.h`), recorded solutions, going back and replays (`playthrough.h`), where a solution breaks (`breakage.h`), medals, the solver, and the checks on a level |
| `formats/` | Reading and writing levels, stories and games, and packing one into a file |
| `render/` | The pictures, the text, the view of a level and the pages of a story |
| `audio/` | The sound effects and the music |
| `ui/` | The controls, the title, the lists of chapters and levels, the hub, playing a level, the map, telling a story, progress and the games left unfinished |
| `editor/` | The level editor: its changes to a level (`level_edit.h`), pieces of levels (`pieces.h`), a story (`story_edit.h`), its pictures (`tile_edit.h`) and the game (`game_list.h`), its screens and its dialogs |
| `starter/` | The starter game; its files are built into the program (`formats/starter.h`) |
| `tools/` | `reluva-tool tilepuzzle` commands (`reluva-tool help tilepuzzle` lists them) |

## Tests

- `reluva-tests tilepuzzle` runs its unit tests and its engine test
  (`tests/engines/tilepuzzle/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Ground:** what a cell is made of: floor, a wall, water, a door
  ([rules.md](systems/rules.md#ground)).
- **Thing:** what's in a cell: the player, a gem, a key, a boulder or a
  creature ([rules.md](systems/rules.md#things)).
- **Tick:** a sixtieth of a second, the game's smallest step of time.
- **Solution:** the moves that beat a level, kept in its file as proof that
  it can be beaten ([level.md](formats/level.md#the-solution)).

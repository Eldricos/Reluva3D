# Platformer: how it was worked out

Nothing in this engine was reverse engineered: it is a design of Reluva's
own, and this page says where that design came from, so that it stays
clear of any other game's.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from any game's code,
  leaked or published, nor from memory of one.
- **No other game's code, text or assets are in this repository.** The
  engine's art is drawn by its own code, its sounds are made by it, its
  music is written in its sample's source, and its levels are built there.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The genre's general ideas,** as anyone who has played the side-scrolling
  platform games of the early 1990s knows them: a world map with level
  entrances, a pogo stick, climbing poles, grabbing ledges, key gems that
  open doors, enemies a shot stuns, a score box and a status window. Ideas
  of play are not any game's code, art or text; the engine has its own
  names, characters, pictures, sounds, music and levels.
- **Nothing else:** no game's executable, data files, manuals or
  screenshots were read to make it.

## Methods

The rules were written to be simple to state and test, then tried with
the unit tests ([TESTING.md](TESTING.md#unit-tests)) and by looking at
screenshots of the scripted runs. The numbers of
[physics.md](systems/physics.md#the-numbers) are what made the sample's
gaps and walls work, not measurements of anything.

## The tools

`reluva-tool help platformer` lists the engine's commands
(`src/engines/platformer/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool platformer new-game <folder> [title] [--empty]` | Writes the sample game into a new folder; `--empty`, a game.ini and one level only |
| `reluva-tool platformer export-art <folder>` | Writes the engine's own tiles.png, tiles.ini, sprites.png and sprites.ini, to start a game's own art from |
| `reluva-tool platformer export-words <file.txt>` | Writes the engine's own words in English, each key with its room, as a game's `lang/<code>.txt` to translate ([lang.md](formats/lang.md)) |
| `reluva-tool platformer check <folder>` | Reads a game's game.ini, art and every level (`.lvl` in any case), and says what's wrong with them and with the game as a whole, as the editor's Check does ([objects.md](systems/objects.md#checking-a-game)), each problem after its level's file; exits with 1 if there's any |
| `reluva-tool platformer render <folder> <level.lvl> <out.png>` | Draws a whole level as it starts, its objects in place (those of Hard, so every one), into a picture, without its weather and dark, so that every tile shows |

## Working files not included

None.

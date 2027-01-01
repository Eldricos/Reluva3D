# The Director engine

Macromedia Director is an authoring tool for multimedia titles. Its
player shows a movie's score frame by frame and runs the scripts in it,
written in Lingo. Reluva is to play the movies itself, without the
player's program. The engine is meant for a family of games, Battlegammon
first. Engine id `director`, in `src/engines/director/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Battlegammon](games/battlegammon/README.md) | `battlegammon` | Cosmi, 1999 | Windows | English | It can be played to the end; it hasn't been compared with the original yet |

Many games of the 1990s were made with Director. No other has been looked
at. Versions of Director differ in their files and in Lingo;
Battlegammon's is version 6.

## Where it stands

It recognises Battlegammon, imports it, checks its files and plays its
movies with their scripts: the opening, the menu, the options and the
three boards, where backgammon can be played. It reads all that the game's movies and casts hold: pictures, sounds,
fields, film loops, the score and the scripts ([formats/](formats/)). It
plays a score with its pictures, films, sounds and dissolves
([stage.md](systems/stage.md)), and runs Lingo as far as these movies use
it ([lingo.md](systems/lingo.md)). What comes next is in
[Battlegammon's plan](games/battlegammon/PLAN.md).

## Using it

Each game's page says how to add it:
[Battlegammon](games/battlegammon/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [formats/](formats/) | Director's own files: [movies and casts](formats/movies.md), [cast members](formats/cast-members.md), [palettes](formats/palettes.md), [the score](formats/score.md), [scripts](formats/scripts.md) |
| [systems/](systems/) | How Director's player behaves: [the stage](systems/stage.md), [running Lingo](systems/lingo.md) |
| [games/](games/) | A folder per game, for what was worked out from it: [Battlegammon](games/battlegammon/README.md) |

Director's files are described here, as they are Macromedia's and not one
game's. So far they are known from Battlegammon's alone. Everything else
goes in a game's folder, and moves up here once another game is found to
share it.

## Code

| Path | What |
|---|---|
| `director.cpp` | The `MetaEngine` (what the launcher says of each game, making an `Engine`) and the `Engine` |
| `detection.cpp` | Recognising the games, importing them, checking their files |
| `formats/` | Readers of Director's files: `movie_file.cpp`, a file's chunks; `cast.cpp`, its members; `bitmap.cpp`, `palette.cpp`, `sound.cpp`, `field.cpp`, what they hold; `score.cpp`; `script.cpp`; `transition.cpp`; `movie.cpp`, a movie with the casts it links |
| `lingo/` | Lingo: its values, its bytecode run, the functions of values alone |
| `player/` | A movie played with its scripts: `player.cpp`, the events and the mouse; `commands.cpp`, `properties.cpp`, what scripts ask for; `xtras.cpp`, `dialogs.cpp`; `input.cpp`, the player's own controls |
| `stage/` | Playing a score: `score_player.cpp`, its frames in time; `painter.cpp`, drawing one; `pictures.cpp`, `text_painter.cpp`, `film.cpp`, `dissolve.cpp`, what is drawn |
| `battlegammon/` | Battlegammon's own library: `rules.cpp`, its commands; `game.cpp`, `board.cpp`, `computer.cpp`, the game; `places.cpp`, `save.cpp`, `saved_games.cpp`, its files; `corrections.h`, what its scores have wrong |
| `metadata/` | Each game's details in the launcher |
| `pages/` | The data viewer, in `reluva-viewer`: a page each for the members, the scores and the scripts |
| `tools/` | `reluva-tool director` commands (`reluva-tool help director` lists them) |

## Tests

`reluva-tests director` runs its unit tests and its engine test
(`tests/engines/director/`). What they cover, and what to check by hand:
[Battlegammon's TESTING.md](games/battlegammon/TESTING.md).

## Terms

- **Movie:** a Director file with a score, `.dir`, or `.dxr` once
  protected ([movies.md](formats/movies.md)).
- **Cast, cast member:** a movie's pictures, sounds, scripts and so on,
  numbered. A movie has a cast of its own and can link others, `.cst`, or
  `.cxt` once protected ([cast-members.md](formats/cast-members.md)).
- **Score:** what is on the stage in each frame
  ([score.md](formats/score.md)).
- **Stage:** the movie's picture, in its window.
- **Channel, sprite:** the score has numbered channels, drawn from the
  first to the last. What a channel holds in a frame is a sprite: a
  member, its place, its size and its ink.
- **Ink:** how a sprite is drawn over what is behind it.
- **Film loop:** a member that is a small score of its own, played as one
  sprite.
- **Lingo:** Director's script language, kept in the files as bytecode
  ([scripts.md](formats/scripts.md), [lingo.md](systems/lingo.md)).
- **Behaviour:** a script attached to a sprite or a frame, with settings
  of its own there.
- **Xtra:** a library that adds commands to Lingo, `.x32` on 32-bit
  Windows.

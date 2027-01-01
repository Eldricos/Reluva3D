# Tile Puzzle: playing a level

> **Status:** done · **Code:** `src/engines/tilepuzzle/game/playthrough.h` · **Confidence:** Reluva's own

## Overview

What the game does around the [rules](rules.md): picking a level, from lists or
by walking to it, stories, going back a move or having lives, a map, leaving
and coming back, medals, and the player's best run, to be watched or raced
against.

## How it works

### Chapters

*Play* on the title leads to a list of the game's levels, any of which can be
played. A game with [chapters](../formats/pack.md#chapters) has a list of those
first, and then one of the levels of the chapter picked.

- A chapter that needs levels beaten or medals won is shut until the player has
  them, and says how many they have. The first is always open.
- One that has been open stays open: if any of its levels has been beaten, it's
  open whatever it needs by now.
- Levels before the first chapter are in one of their own, under the game's
  title. A chapter without levels isn't shown, and with only one left, neither
  is the list of them.

Winning says which chapter that opened. *Next level* leads from a chapter's
last level into the next one, passing over those that are shut, and the card
says what the one after this needs, unless it opened another and has to say that
the progress can't be saved, too. Back in the lists, the level played last
is picked, or the one after it if it was beaten for the first time.

### The hub

A game can have a [hub](../formats/pack.md#the-hub): *Play* then leads into
it, and the player walks to the levels. It goes by the same
[rules](rules.md) as they do, but for these:

- Standing on a level door says which level is behind it, the best run and
  medal, and, if its chapter is shut, what that needs. *Select* or a click goes
  in.
- A door is dark blue at first, barred while its chapter is shut, and green
  once its level is beaten, with the medal won on it.
- A chapter that opens works the gates, burrows, jets, traps and golems of its
  colour, as a switch would: red for the first, then blue, green, yellow,
  purple and cyan. Those after the sixth have no colour, and only their doors
  to hold anyone up.
- Leaving a level, won or not, leads back to its door; so does starting the
  game again. A won level's card has no *Next level*.
- There's no time limit and no going back a move. After an accident the player
  is at the last door gone in by, or at the start, and everything else as it
  was at first. *Restart* leads to the start too.
- Its exit, if it has one, leads to the title, as *Leave* does. It needs its
  gems like any other.
- *Menu* has the map, and the lists of levels, where stories can be read again.

### Stories

A game can have [stories](../formats/story.md), which are told by themselves
once:

- **before a level:** as the player comes to it, if it hasn't been beaten yet,
  once each time the game is started, and again once the editor has been opened;
- **after a level:** half a second after its first win, before the card that
  says it's complete;
- **the ending:** after the first win that leaves no level to be beaten,
  whichever it is. That level's own story goes first, and the card has no *Next
  level*.

*Select*, a click or going right turns the page, *Rewind* or going left turns
it back, and *Menu* leaves the story. For the first half second it takes no
control, nor does the card after it, so that a key still down from the game
passes nothing over.

Both of a level's stories can be read again with *Read its story* on the card at
its start, the one after it once it's beaten; the ending from the last line of
the list of chapters, or of levels in a game without any.

### Going back

A game has either this or [lives](#lives).

*Rewind* takes back the last move: the level is as it was when the player set
off for it, with everything that has happened since undone, the time too. Held
down, it takes back one move after another, to the start of the level. It works
after losing as well.

Time then stands still, and the status bar says *Move to go on*: moving starts
it again, and so does *Select*, for waiting where one is.

A **move** is setting off for another cell. Being carried on by ice, rollers or
a teleporter isn't a move of its own, nor is pushing against something that
doesn't give.

A win counts as if the moves taken back had never been made: they aren't in the
recording, nor in the count of moves.

### Lives

A game can give its players [lives](../formats/pack.md#layout) in place of going
back a move. The status bar has how many are left.

- Losing a level costs one, and so does starting it again once a move has been
  made. *Restart* then only pauses the game, with *Start again* picked: one key
  pressed by mistake isn't to cost a life.
- A level that's been beaten is played for nothing from then on, so nobody has
  to fear for what they have by trying for a better medal.
- Each treasure that wasn't found in any win of its level before gives a life,
  once the level is won, up to 99.
- With the last life, all that was won in the level's chapter is lost: its wins,
  medals, treasures, best runs and games left. In a game without chapters that's
  the whole of it. The player then has as many lives as at first, and the other
  chapters as they were. One that shuts by it is left: for the list of chapters,
  or for the start of the hub.
- A game can still be [left and come back to](#leaving-and-coming-back), but one
  that's lost isn't kept.

Accidents in the hub cost nothing, and nor do levels tried out from the editor,
where going back a move always works.

### The map

*Level Map* shows the whole level as it stands, with a flashing frame around
the player. Of a [dark level](rules.md#the-dark) it has only what the player
has seen so far, without the creatures they don't see now. The game stands
still meanwhile, and until the player moves afterwards. It works from the card
at the start too, while paused and after losing; *Select*, *Menu* or a click
goes back. A paused game offers it as well.

It's drawn at twice the game's resolution: with whole tiles up to 40 by 24
cells, half of each pixel row and column up to 80 by 48, and beyond that a
plain colour for each cell, as on the editor's small map.

### Leaving and coming back

A game that's left before its end is kept, and the card at the level's start
offers *Go on where you left* first. It can still go back move by move to the
start, and wins as if it had never been left. Time stands still until the player
moves.

- It's kept as the game is paused, as the level is left, and as the program is
  closed.
- A game that's lost is kept as it was before its last move, but for one with
  [lives](#lives). Without a move made, nothing is kept, and what was stays.
- Each level has one game kept. It goes once the level is won, and isn't offered
  any more once the level itself has changed, but for its title, hint, medals
  and solution.
- A race goes on without the pale copy.

The list of levels has a small arrow beside those with a game kept, and
starts at the one left last. *Continue Game* in the launcher goes straight into
one.

### The speed

*Game Speed*, in the launcher's settings for the game, slows a level and the
hub down to half. Creatures, time limits and the player slow alike, so a level
is the same puzzle: solutions, medals and best times, which count the game's
own seconds, mean what they do at full speed. Menus, stories, the editor and
the music aren't slowed, but a level tried out from the editor is.

### Medals

A win in few enough moves gets a gold, silver or bronze medal, however long it
took. A level can say how many moves each may take
([level.md](../formats/level.md)). If it doesn't, they go by its solution: as
many moves for gold, a fifth more for silver and a half more for bronze, both
rounded up. A level without either has no medals.

The card at a level's start says what the next medal takes, and the list of
levels shows the best one won, the fewest moves and the best time.

### Treasures

A level can have treasures, which its exit doesn't ask for. The status bar and
the card at the end say how many of them were found, and the card at the start
the most in any one win so far. That needn't be the best run: with every
treasure, it's seldom the shortest. A chapter can
[need](../formats/pack.md#chapters) a number of them.

### The best run

The game keeps the moves of the win with the fewest, or of the faster of two
with as many. From the card at the level's start it can be

- **watched:** it's played back, faster while a way is held, until *Select* or
  *Menu*;
- **raced:** a pale copy of the player goes along as they did then. It touches
  nothing, and goes back in time when the player does.

The run just won can be watched from the card at the end.

### What's kept

`progress.txt` in the game's save folder: a first line `tilepuzzle progress 3`,
then a line for each level beaten.

```text
tilepuzzle progress 3
205 16 2 D10W1R20W37R50D10R66W1D10 levels/small-room.txt
```

| Field | What |
|---|---|
| `205` | The fastest win, in ticks |
| `16` | The fewest moves of a win |
| `2` | The most treasures found in a win |
| `D10W1...` | That win's moves, written as a [solution](../formats/level.md#the-solution) is |
| `levels/...` | The level's file, to the end of the line |

The three needn't be the same win. Files from before there were treasures start
with `tilepuzzle progress 2`, and have no number of them. Files without the
first line are from before moves were counted, and have only the time and the
level; once they're written again, a `-` stands for what isn't known.

`hub.txt`, beside it, has the player's place in the hub: a first line
`tilepuzzle hub 1`, then the file of the level gone in to last.

`lives.txt` has the lives left, in a game that has them: a first line `tilepuzzle
lives 1`, then the number. It's there once a life has been lost or won.

`unfinished.txt` has the games left: a first line `tilepuzzle
unfinished 1`, then a line for each, the last one left first.

```text
tilepuzzle unfinished 1
1798214400 a1d71aefd31d27d4 3 R30W5 levels/small-room.txt
```

| Field | What |
|---|---|
| `1798214400` | When it was left, in Unix seconds |
| `a1d7...` | A hash (64-bit FNV-1a) of the level's file without its title, hint, medals and solution |
| `3` | The moves made |
| `R30W5` | What was held on each tick, written as a [solution](../formats/level.md#the-solution) is |
| `levels/...` | The level's file, to the end of the line |

A game of more than ten hours can't be kept. The file is held to a megabyte,
the oldest games going first.

A level can change after it has been won. If the best run doesn't beat it any
more, it isn't offered, and the next win takes the place of all that was kept.

## In Reluva

`Playthrough` holds the level and what has been held on each tick. The rules
have nothing random in them, so it goes back by playing the recording again.
To be quick about it, it starts from the last of up to 64 copies of the level
kept on the way, two seconds apart at first and further in a long game.

`Replay` plays a recording back, and `playerPath` has where its player is on
each tick, for the ghost. `medalMoves` and `medalFor` (`game/medals.h`) give
the medals, and `Progress` (`ui/progress.h`) keeps the rest.
`Unfinished` (`ui/unfinished.h`) keeps the games left: `resumed` plays one again up to
where it was, and refuses it if the moves don't add up, as after a change to
the rules. `drawMap` (`render/view.h`) draws the map. Which chapters are
open isn't kept: `standing` (`ui/standing.h`) works it out from what's been won.
`HubScreen` (`ui/hub_screen.cpp`) walks the hub, and tells its `World` how each
level door stands.

## Sources and checks

- **Where the facts come from:** all of it is this engine's own.
- **How it was checked:** `tilepuzzle.unit.solutions` goes back through games
  with every kind of move, after a loss, and through one of 1,500 moves, and
  compares each stop with how the level was. It also checks medals, replays
  and the ghost's path; `tilepuzzle.unit.formats` checks what's kept, old
  files and changed levels among it. `tilepuzzle.unit.formats` and
  `tilepuzzle.unit.screens` leave games, lost ones too, and go on with them, from
  the launcher as well, and look at the map at each of its sizes.
  `tilepuzzle.unit.screens` loses lives, gives them up and wins them, and walks a hub into its levels and back as well. `tilepuzzle.unit.chapters` checks when a
  chapter opens and where a player goes next. `tilepuzzle.engine` goes back,
  watches and races with the keys, opens a chapter, and is told stories.

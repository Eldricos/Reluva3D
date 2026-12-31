# Battlegammon: unconfirmed items

What Reluva does that hasn't been checked against the running original,
which a recording of it would settle.

## Read from the code, not seen running

- **What the inks clear, and what is blended**
  ([stage.md](../../systems/stage.md#drawing-a-frame)). Pieces dying over
  a board would show it.
- **The opening's times** ([stage.md](../../systems/stage.md#tempo)): 9.7
  seconds of logos, 25.6 of film. A recording from its first frame.
- **The order of events, and what `go` does in a handler**
  ([lingo.md](../../systems/lingo.md#events)). The menus and boards work
  by them.

## Seen running, not traced in the code

None yet.

## Inferred

- **What each frame of the main movie is,** and how the movies follow each
  other ([movies.md](systems/movies.md)). A recording from the logos to
  the credits.
- **When sounds start and stop, and how film loops move**
  ([stage.md](../../systems/stage.md#sounds)). A recording with sound.
- **The dissolve's pace** between the logos
  ([stage.md](../../systems/stage.md#transitions)): even over its 1.25
  seconds. The same recording, frame by frame.

- **Which way round a 1-bit picture is:** a set bit is black
  ([cast-members.md](../../formats/cast-members.md#bitmaps)). The mouse
  cursor over the dice would show it.
- **The stage's colour,** black
  ([movies.md](../../formats/movies.md#drcf-the-movies-settings)). Any
  frame that leaves part of the stage empty.
- **Which palette the score's -102 is**
  ([palettes.md](../../formats/palettes.md#where-they-are)). It matters
  only on a screen of 256 colours.

- **How a field looks:** its background, and its text's size
  ([stage.md](../../systems/stage.md#drawing-a-frame)). The names and the
  message under a board.
- **Where a piece stands:** its place is its registration point
  ([cfg.md](formats/cfg.md)). A recording of any board.
- **When a film loop goes on** in a script that updates the stage
  ([lingo.md](../../systems/lingo.md#sprites-changed-by-scripts)). A
  piece dying would show it.

- **Which films the spaceship's crystals show**
  ([movies.md](systems/movies.md#the-boards-pieces)): that the original
  shows the wrong ones, and stops at one hit in five. A few hits on that
  board.
- **What follows a victory** ([movies.md](systems/movies.md#from-one-movie-to-the-next)):
  the film, the box, and the next game's board. A recording of any.

## Guessed

- **How fast the scripts' loops turn, and how long `updateStage` takes**
  ([lingo.md](../../systems/lingo.md#in-reluva)). A piece's move, timed
  in a recording.

- **How 16-bit pictures get their full colour:** each five bits become
  eight with the top three repeated below them
  ([cast-members.md](../../formats/cast-members.md#in-reluva)). Exact
  colours from a recording without loss, or the player's code.

- **How a blend is rounded and a picture stretched**
  ([stage.md](../../systems/stage.md#in-reluva)). A recording without
  loss, or the player's code.

## Settled

None yet.

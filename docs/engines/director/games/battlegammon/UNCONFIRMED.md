# Battlegammon: unconfirmed items

What Reluva does that hasn't been checked against the running original. One
[recording](REVERSE_ENGINEERING.md#the-recording) of it has been; each item
says what would settle the rest.

## Read from the code, not seen running

- **The exact edges of what the inks clear, and how blends look**
  ([stage.md](../../systems/stage.md#drawing-a-frame)). The boards, the
  menu and the deaths look the same in the recording, but it is too soft
  to compare pixels.
- **The finer order of events, and what `go` does in a handler**
  ([lingo.md](../../systems/lingo.md#events)). Only the player's code
  would show more than the menus and boards working as recorded.

## Seen running, not traced in the code

- **How fast a dying piece's film goes**
  ([lingo.md](../../systems/lingo.md#open-questions)): far faster than 30
  frames a second on a computer of about 2010. One of 1999 would show what
  its author saw.

## Inferred

- **When the other sounds start and stop**
  ([stage.md](../../systems/stage.md#sounds)). In the recording the clicks
  and some of the deaths' were found by their sound, but not timed.
- **Which way round a 1-bit picture is:** a set bit is black
  ([cast-members.md](../../formats/cast-members.md#bitmaps)). The mouse
  cursor in a recording of the game's own size would show it.
- **Which palette the score's -102 is**
  ([palettes.md](../../formats/palettes.md#where-they-are)). It matters
  only on a screen of 256 colours.
- **The dissolve's pace** between the logos
  ([stage.md](../../systems/stage.md#transitions)): even over its 1.25
  seconds. The recording is too small there to see the pattern.
- **One hit in five of the spaceship's white crystals stops the script**
  ([movies.md](systems/movies.md#the-boards-pieces)). Neither of the two
  hits in the recording was one.
- **What follows a victory**
  ([movies.md](systems/movies.md#from-one-movie-to-the-next)): the film,
  the box, and the next game's board. A recording of any.

## Guessed

- **How fast the scripts' loops turn**
  ([lingo.md](../../systems/lingo.md#in-reluva)). The same as for a dying
  piece's film.
- **How 16-bit pictures get their full colour:** each five bits become
  eight with the top three repeated below them
  ([cast-members.md](../../formats/cast-members.md#in-reluva)). Exact
  colours from a recording without loss, or the player's code.
- **How a blend is rounded and a picture stretched**
  ([stage.md](../../systems/stage.md#in-reluva)). A recording without
  loss, or the player's code.

## Settled

All on 1 January 2027, by the recording:

- **The opening's times:** 9.7 seconds of logos and 25.6 of film, within
  half a second with the film's loading.
- **How the movies follow each other,** from the logos to the credits,
  which stay for 5 seconds.
- **The stage's colour** is black.
- **When a throw's sound starts:** within a tenth of a second of the
  dice, in the 18 throws it was clearest in.
- **How a field looks:** its white background, its text's size, and its
  box, which is lower than a line.
- **Where a piece stands,** on each board.
- **How long `updateStage` takes:** as long as the computer needs, 0.6 ms
  there. 5 had been guessed.
- **The spaceship's white crystals** show a death where they come back on
  the bar.

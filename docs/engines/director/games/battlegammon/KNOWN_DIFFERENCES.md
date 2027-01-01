# Battlegammon: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The game is copied from its CD** and needs neither the CD nor an
  install. The original runs from the CD
  ([files.md](formats/files.md)).
- **Saved games have a folder of their own,** Reluva's. The box to open
  one lists those there and the one on the CD, and has no folders to
  choose from. The original showed Windows' own box.
- **The boxes and the help are drawn by Reluva,** in the game's window.
- **A dying piece takes its time.** Its film goes on with the turns of a
  script's loop, 30 a second here. On a computer of 2010 the original ran
  it so fast that it only flickers.
- **Text is in Reluva's own Arial,** whose letters are as wide as
  Windows' ([truetype.md](../../../../common/truetype.md)).

## Bugs fixed

In the spaceship's board ([movies.md](systems/movies.md#the-boards-pieces)):

- **The white crystals have their own films.** In the original each is the one
  after the one meant, and one hit in five asks for a film that isn't
  there, which stops the script.

In the library ([rules.md](systems/rules.md)):

- **A die is never a 7.** The original throws one in 32,768 so; it is a 6
  here.
- **A victory's points are paid once.** The original pays them again when
  the view is changed, the last move undone or the game opened, once it
  is won.
- **Undoing the winning move takes the victory back,** and its points. In
  the original the game stays won.
- **A game opened at a turn's end goes on from its own board.** The
  original keeps the opening position as the next one: the next throw
  records it in the history, and undo goes back to it.
- **A very long game keeps its newest 1,600 positions for undo.** The
  original writes past the end of its room.

## Not yet as the original

- **Which play the computer makes when it picks one that isn't there.**
  In about one game of 600 the original makes one left in memory from an
  earlier turn; here it picks again
  ([rules.md](systems/rules.md#more-than-20-plays)).

## Additions outside the game

- **Continue Game** in the launcher opens a saved game without the logos
  and the menu.
- **A controller can play it.** The original takes the mouse alone. The
  left stick moves a pointer that Reluva draws, and the south button
  clicks and drags; *Configure Game Actions...* puts the pointer, the
  button, and the boxes' Enter and Escape on any other input. The help has
  controls of its own for it, and a saved game's name is typed on a
  keyboard.

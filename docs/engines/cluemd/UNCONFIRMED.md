# Clue: Master Detective: unconfirmed items

What Reluva does that hasn't been checked against the running original. What's
not sure about the parts Reluva doesn't do yet is marked on their own pages.

## Read from the code, not seen running

- **A player with nowhere to step to** can only end the turn. It takes several
  others in the way at once
  ([playing.md](systems/playing.md#moving)). The function that decides it
  gives the same answers as Reluva's, called on its own.

## Seen running, not traced in the code

None yet.

## Inferred

- **Other releases' files.** *Verify Game Files* asks for as many cards,
  figures and letters as this release has, and for its text and board to have
  the same shape in the program
  ([program-data.md](formats/program-data.md#in-reluva)). Another release
  would settle whether its own are the same.

- **The picture's shape** on a monitor of 1989: 4 by 3, the shape of its whole
  screen ([interface.md](systems/interface.md#how-it-works)). The player could
  turn its knobs, and the game has nothing that says. A photograph of the game
  on such a monitor would settle it.

## Guessed

- **How the bell sounds:** a square wave of 896 Hz for half a second
  ([interface.md](systems/interface.md#the-bell)). The computer's own program
  makes it, not the game. 896 Hz is what
  [notes on the PC's timer](https://ic.unicamp.br/~celio/mc404s2-03/8253timer.html)
  have the speaker at; no source we can use gives the length. DOSBox 0.74-3
  makes no sound for it. A recording of a PC of the time would settle both.

## Settled

- **Whether a player may stay in a room** with steps left: they may not. From
  the code, then seen in DOSBox: a click on the dice there goes back to
  choosing the way ([playing.md](systems/playing.md#moving)).
- **What happens when everybody has accused wrongly:** it's back to the choice
  of players, with nothing said. From the code, then seen in DOSBox.
- **What *Pointer* does**, in the Options menu: it changes the magnifying
  glass for an arrow, and back. From the code, then seen in DOSBox
  ([interface.md](systems/interface.md#the-pointer)).

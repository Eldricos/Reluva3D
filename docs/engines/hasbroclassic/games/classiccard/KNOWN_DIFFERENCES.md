# Parker Brothers Classic Card Games: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Not everything is imported:** the board games' movies on the CD, which
  this game never plays, and what's only for Windows
  ([systems/game-files.md](systems/game-files.md#in-reluva)).
- **It plays without its CD:** an install alone starts, where the original
  asks for the CD ([systems/running.md](systems/running.md#without-the-cds-files)).
- **Over a network, only by TCP/IP:** a modem, IPX and the MSN Gaming
  Zone aren't offered. *Modem* and *IPX* are grey, as on a computer
  without them ([systems/network.md](systems/network.md)).
- **Over a network, only with other copies of Reluva:** it doesn't talk to
  Microsoft's DirectPlay, so not with the game on Windows.
- **Full screen DirectDraw, 800 by 600 in 256 colours,** whatever an
  install was set to.

## Bugs fixed

- **Quitting:** as it leaves, the program looks for a picture before it
  has read which one, and could stop with an error
  ([systems/running.md](systems/running.md#quitting)).
- **Carrying a card in Mille Bornes:** away from every place for one, the
  program could look at a board that isn't there, and stop
  ([systems/running.md](systems/running.md#carrying-a-card-in-mille-bornes)).
- **Saying *Go* in Cribbage over a network:** the button worked in the
  other player's turn too, and said it for them, and the two tables could
  come apart and stop ([systems/network.md](systems/network.md#go-in-cribbage)).
- **A *Second Chance* card in Free Parking over a network:** a special card
  chosen for it was discarded in its player's own copy, but scored 12 to 15
  points in the others
  ([systems/network.md](systems/network.md#second-chance-in-free-parking)).

## Not yet as the original

None known.

## Additions outside the game

- **Continue Game** in the launcher starts the program and goes to a saved
  game with no more clicks
  ([systems/running.md](systems/running.md#continue-game)).
- **The opening movies can be left out,** by an option
  ([systems/running.md](systems/running.md#opening-movies)).
- **Pause:** leaving the window holds the game, and so does Pause/Break
  where it's turned on, but not in a game over a network.

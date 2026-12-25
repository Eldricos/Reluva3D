# Clue: Master Detective: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

| What | The original | Reluva | Why |
|---|---|---|---|
| The opening | Can't be cut short | A press, Enter or Escape goes on to the next picture | It's 16 seconds, each time |
| Typing a name | Only Enter ends it, and the mouse isn't heard. Every other key is typed, Escape and Tab too | A press ends it too, and counts where it's made; so does Escape. Only letters, digits and signs are typed | A player with only a mouse or a controller could never leave it. What Escape types is a piece of a frame |
| While a name of 6 characters is opened | No `_` until a key is pressed *(from the code)* | The `_` shows at once | An oversight, with nothing else to it |
| Random numbers | 256 of them, always in the same order, and 100 places to start from: soon the same deals come back | Reluva's own, which don't repeat. The original's are an option, *Random Numbers* | The player would know the solution |
| The two dice | Both from one random number | With Reluva's numbers, one for each die | Each throw is then as likely as with real dice |
| Walking into a room, and the ending | Can't be cut short; *Fast Game* leaves out the walks | A press, Enter or Escape cuts them short too | They take from 2 to 8.5 seconds, each time |
| From one screen to another | Each is drawn piece by piece in the dark | It's shown whole, at once | Only the time it took to draw |
| The history of a game | 100 things said, then it asks to print them or start again | As many as there are | There's no paper to run out of |
| Saving and loading | The box shows a drive and its folders, to save anywhere | It shows the saved games there are, all in one folder that the launcher knows. Names that DOS wouldn't allow aren't taken | *Continue Game* and the launcher's copies of saved games need one place |
| Printing the notes and the game | Goes to a printer at the first printer port, in pages | Writes text files, and says where ([printing.md](systems/printing.md)) | Today's computers have no such port |
| Printing with nothing said | Nothing happens | An alert says so | It would look as if it didn't work |
| While the bell rings | The game stops | It goes on: the token flashes at once | Half a second each time |
| Damaged saved games | Loaded as they are | Refused | They could be anything |
| Controls | The mouse, and the keyboard for names and alerts. `DRVKEY.EXE` and `DRVJOY.EXE` stand in for a mouse | The pointer, its button, Escape and Enter can be bound to any key, button or controller. So can *Show Notes*, *Show Cards*, *Accuse*, *Save Game* and *Load Game*, which then need no menu | Reluva's launcher offers it for every game |

## Bugs fixed

| What | The original | Reluva |
|---|---|---|
| Stopping behind somebody | Asks about it even with a way still chosen after snooping, and then ignores a Yes *(from the code)* | Asks only once the way is walked, when Yes means something |
| The same question's name | Has a space too many: `(Name )` *(from the code)* | `(Name)`, as everywhere else |
| The game on paper | Loses a letter of a name now and then | Loses none |
| Loading a game saved while it asks whether to suggest | The panel is there, but does nothing | It asks again |
| Loading one saved at *Next Player* | The panel has to be pressed twice | Once |
| Loading one saved by a player who accused wrongly | Hangs | Goes on with the next player |
| Loading one saved as a computer player walks | Its dice show fewer steps than it has | As many |

## Not yet as the original

Nothing known.

## Additions outside the game

- *Computer Players' Levels*, in the game's options: *Comp 1*, *2* and *3* play
  all alike, as in the original, which never tells them their level; or by it
  ([computers.md](systems/computers.md#the-levels)).
- *Picture Shape*, there too: as the monitors of the time showed it, or with
  square pixels.
- Pausing, as another window is used, or by Pause/Break with *Manual Pause* on:
  the game stops where it is, a walk too.
- *Verify Game Files*: [files.md](formats/files.md#in-reluva).
- The data viewer, `reluva-viewer` ([README.md](README.md#using-it)).

# Clue: Master Detective: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

| What | The original | Reluva | Why |
|---|---|---|---|
| The opening | Can't be cut short | A press, Enter or Escape goes on to the next picture | It's 16 seconds, each time |
| Typing a name | Only Enter ends it, and the mouse isn't heard. Every other key is typed, Escape and Tab too | A press ends it too, and counts where it's made; so does Escape. Only letters, digits and signs are typed | A player with only a mouse or a controller could never leave it. What Escape types is a piece of a frame |
| While a name of 6 characters is opened | No `_` until a key is pressed *(from the code)* | The `_` shows at once | An oversight, with nothing else to it |
| Controls | The mouse, and the keyboard for names and alerts. `DRVKEY.EXE` and `DRVJOY.EXE` stand in for a mouse | The pointer, its button, Escape and Enter can be bound to any key, button or controller | Reluva's launcher offers it for every game |

## Bugs fixed

None yet.

## Not yet as the original

- **The game can't be played** past the choice of players: *[ Start ]* says
  so. What's next: [PLAN.md](PLAN.md).
- **Saving, loading and printing**, in the menus, say that Reluva can't do
  them yet.
- **The picture's shape.** A monitor of the time stretched the 320 by 200
  pixels over a screen of 4 by 3, so each was a fifth taller than wide.
  Reluva shows them square.

## Additions outside the game

- *Verify Game Files*: [files.md](formats/files.md#in-reluva).
- The data viewer, `reluva-viewer` ([README.md](README.md#using-it)).

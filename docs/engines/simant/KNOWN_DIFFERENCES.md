# SimAnt: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **What it writes** goes in Reluva's folder for the game, not in the
  game's own: [running.md](systems/running.md#files).
- **Leaving from outside:** closing Reluva's window or going back to the
  launcher asks Reluva's question, and doesn't offer to save as the game's
  own Quit does.

## Bugs fixed

None.

## Not yet as the original

- **Help isn't shown.** Help in the Window menu, F1 and the help pointer do
  nothing: `SIMANT.HLP` is in the form of Windows 3.0's help, and Reluva
  reads only [3.1's](../../common/winhelp.md).
- **Text** is in Reluva's own fonts where the game asks for Windows' own
  (its menus, titles and dialogs), so its widths differ a little.
- **Music** is played by Reluva's synthesizer, not a sound card's.

## Additions outside the game

- Game Controls, for every key and button.
- The Screen Size option. Windows took its size from its display driver.

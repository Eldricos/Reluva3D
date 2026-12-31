# SimFarm: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **What it writes** goes in Reluva's folder for the game, not in the
  game's own: [running.md](systems/running.md#files).
- **Leaving from outside:** closing Reluva's window or going back to the
  launcher asks Reluva's question, and doesn't offer to save as the game's
  own *Exit* does.
- **Help** opens in Reluva's own viewer, over the game, which waits until
  it's closed. Windows' was a program with a window of its own.
- **The settings file** is made with music and sound effects on, as setup
  writes it, and with the name `Maxine`, which the program uses without one.

- **The airplane doesn't flicker.** The program draws it and at once has
  Windows paint the ground over it, so on a PC it came and went as the
  screen was drawn. In Reluva what's drawn stays until it's been seen
  ([win16-windows.md](../../common/x86/win16-windows.md#how-it-works)).

## Bugs fixed

None. Two are the game's own, and are left as they are:

- the [three sounds the program can't find](systems/game-files.md#three-sounds-it-cant-find);
- the [damaged instruction](systems/running.md#the-damaged-instruction) in
  the *Groundwater* map.

## Not yet as the original

- **Text** is in Reluva's own fonts where the game asks for Windows' own
  (its menus, titles and lists), so its widths differ a little, and so do
  the *H* and *T* on the Map.
- **The *About* window's text** is in the system font, larger than the
  MS Sans Serif it asks for.
- **Music** is played by Reluva's synthesizer, not a sound card's.
- **The CD's on-screen manual** opens as a web page, not in its own viewer,
  and without most of its pictures
  ([why](systems/help.md#the-users-manual)).

## Additions outside the game

- **Screen Size:** a larger desktop, as Windows had with another driver.
- **Music Instruments:** the player's own sound font.
- **Game Controls, Continue Game and Manual Pause,** as for other games.

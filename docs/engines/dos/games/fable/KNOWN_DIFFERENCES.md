# Fable: known differences from the original

Where Reluva knowingly differs from the game on a PC. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The CD is a folder.** The game reads its CD from drive D:, which is
  the copy of the CD's files in the game's folder (`CD/`), its volume's
  label made up for the game's check; the disc needn't be in a drive
  ([the DOS machine](../../../../common/dos/machine.md)).
- **Its settings are written for it.** On a PC its setup writes
  `FABLE.CFG` with the sound card the player chose; Reluva writes its
  own copy in the saves folder each time the game starts, naming the
  card of the game's *Sound Card* setting and keeping the install's
  language and type
  ([README](README.md#using-it)). The game's own `FABLE.CFG` stays as it
  was.
- **Its card is a Sound Blaster's or none**, by the game's setting,
  whatever card the player's setup chose: none of the setup's other
  cards (the AWE32's own sounds, the Gravis UltraSound and the rest).
- **The pointer is the host's.** A mouse moves the game's pointer by
  its motion; Reluva puts it where the host's pointer is, over the
  window. The title menu's choice follows the pointer's height across
  the whole window, not a place on the screen
  ([the mouse](../../../../common/dos/machine.md#what-reluva-supports)).

## Bugs fixed

None known.

## Not yet as the original

- **Its sound's smoothing.** The card's output runs in a straight line
  between the game's samples, where a real card's filter smooths them
  its own way ([the Sound Blaster](../../../../common/pc/sound-blaster.md#the-dsps-time)).
- **Saving and restoring** haven't been checked: the game's menu for
  them in play wasn't found (Escape, F1 and the right button do nothing
  seen in the first scene).
- **No Game Controls or pause by Pause/Break**
  ([README](README.md#in-the-launcher)).

## Additions outside the game

- `reluva-tool dos play`, playing the game from a script for its tests
  ([the engine](../../README.md#using-it)).
- **Continue Game**, with Keep the Machine on Quit: the game's PC kept
  on quitting and put back, where the game was, not a save of its own
  ([the engine](../../README.md#continue-game)). Held notes of MIDI
  music are lost at the restore, sounding again at their next note.

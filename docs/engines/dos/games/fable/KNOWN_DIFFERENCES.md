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
  own copy in the saves folder, with no sound card, each time the game
  starts, keeping the install's language and type
  ([README](README.md#using-it)). The game's own `FABLE.CFG` stays as it
  was.
- **The pointer is the host's.** A mouse moves the game's pointer by
  its motion; Reluva puts it where the host's pointer is, over the
  window. The title menu's choice follows the pointer's height across
  the whole window, not a place on the screen
  ([the mouse](../../../../common/dos/machine.md#what-reluva-supports)).

## Bugs fixed

None known.

## Not yet as the original

- **No sound.** No speech, music or effects: the machine has no sound
  card for HMI's driver to find, so the game runs with none (the
  expansion plan's [D9](../../../../expansion-plan.md#d-dos-games)).
- **A reply chosen in a talk leaves it waiting.** In the first scene,
  clicking one of the hero's replies leaves the talk on that panel, and
  the game goes no further; left alone, the talk goes on by itself. Its
  cause isn't traced; that the reply is spoken, and its line never ends
  without a sound card, is a guess ([UNCONFIRMED.md](UNCONFIRMED.md)).
- **Saving and restoring** haven't been checked: the game's menu for
  them in play wasn't found (Escape, F1 and the right button do nothing
  seen in the first scene).
- **No Game Controls, Continue Game or pause by Pause/Break**
  ([README](README.md#in-the-launcher)).

## Additions outside the game

- `reluva-tool dos play`, playing the game from a script for its tests
  ([the engine](../../README.md#using-it)).

# Fable: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The pointer's units.** The game's mouse handler, at 11619Dh, keeps
  the driver's CX and DX divided by 4 as its pointer, unless a flag at
  165E1Ah is set; the function at 116514h sets the driver's range (07h,
  08h) to four times the one it's given, 0 to 640 across and 40 to 440
  down for its scenes, 0 to 128 and 0 to 256 for its title menu, and
  moves the pointer there (04h). How a real driver's place and the
  game's pointer move together on a PC would settle the scale Reluva
  uses ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md)).
- **The buttons' state.** The handler sets a word at 15D27Ch to 1 when
  the left button goes down, to 2 for a second press within 20 of the
  game's ticks (the word at 165E2Ch), and to 0 when it goes up; the
  game reads it, and most of its readers clear it.

## Seen running, not traced in the code

- **The disc's label.** With the CD's folder as drive D: and no label,
  or another, the game says "CD-rom missing"; with `FABLE_ENGLISH` it
  starts.
- **The sound driver.** With the AWE32 its install's `FABLE.CFG`
  names, the game waits looking for the card; with DeviceID 0 or -1 it
  runs with no digital sound; without a `[DIGITAL]` part it says
  "Config file missing".
- **The CD's `FABLE.EX_`** is the install's `FABLE.EXE`, byte for byte,
  on this release.

## Inferred

- **DeviceID -1 is no card**, from the CD's `SETUP.INI`, whose
  `[DIGITAL]` list starts with "No Digital Device, -1".

## Guessed

- **Why a chosen reply waits:** that the hero speaks it, and the game
  waits for the speech to end, which it can't without a sound card. A
  run with a sound card (D9), or the talk's code traced, would settle
  it.
- **`[PROGRAM]`'s Language and Type** (3 and 3 on this release's
  install): what they mean isn't known; the engine keeps the
  install's.

## Settled

None yet.

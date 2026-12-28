# Fable

Fable (Simbiosis Interactive for Telstar Electronic Studios, 1996), a
point-and-click adventure: its DOS program, `FABLE.EXE`, a DOS/4GW LE
program, run on [Reluva's DOS machine](../../../../common/dos/machine.md)
by the [`dos` engine](../../README.md). Game id `fable`, in
`src/engines/dos/fable/`.

## Releases

| Release | How it's recognised | Notes |
|---|---|---|
| English CD, 1.00E | The install's `FABLE.EXE`, `PART1.DAT` to `PART4.DAT`, `HERO.DAT` and `MISC.DAT`, by their MD5s and sizes (`kVariants`, `fable.cpp`); the CD by its `DISK.ID`, "FABLE V1.00E" | The disc's label is `FABLE_ENGLISH`; the CD also has `FABLE.EXW`, a Windows program, which Reluva doesn't run |

The CD's program is `FABLE.EX_`, the same bytes as the install's
`FABLE.EXE` *(seen, not traced)*. Other languages' releases aren't
known to Reluva.

## Where it stands

- **Plays:** the logos and the story's pages, the title menu (by mouse
  and keyboard) and its music, a new game, its first scene: the talk
  spoken, a reply chosen and answered, and the hero walking where he's
  clicked. The Restore Game panel opens, its slots empty. Its sound is
  an SB16's ([the Sound Blaster](../../../../common/pc/sound-blaster.md)).
- **Not yet:** saving isn't checked, nor anything past the first
  scene ([known differences](KNOWN_DIFFERENCES.md)).

Its machine: drive C: the game's folder, D: its CD's files (`CD/`), a
CD under MSCDEX whose volume has the disc's label, which the game
checks: with another it says "CD-rom missing" *(seen, not traced)*.
The program runs at 50 million instructions a second, in time with the
wall clock.

## Using it

Add the game in the launcher (*Import Game...*) from its CD (the disc,
a copy of its files, or its image, a cue sheet or an .iso), which
copies what its setup installs and the CD's top files into `CD/`; or
from its install, then *Add Disc...* for the CD. Without the CD's
files, the launcher says what's missing (*Discs Needed*). The game
needs nothing else: not `DOS4GW.EXE`, nor its setup.

- **Its settings.** The game reads `FABLE.CFG`; the engine writes one
  in the saves folder, with the install's own language and type
  (`[PROGRAM]`, whose values aren't known), and leaves the game's own as
  it was. Its sound card (`[DIGITAL]`) is the machine's, as the game's
  *Sound Card* setting chooses
  ([the machine's settings](../../README.md#the-machines-settings)), at
  220h and IRQ 5:
  - the SB16 (the default) with DMA 5 and DeviceID E018h, HMI's driver
    for an SB16's 16-bit stereo (in the game's `HMIDRV.386`). The driver
    moves its samples on the one DMA channel it's given, so it gets the
    16's high one *(seen, not traced)*;
  - the Pro and Pro 2 with DMA 1 and E001h, the 2.0 with E000h, as the
    CD's `SETUP.INI` names them;
  - none as "No Digital Device", -1.

  The game's music plays on each card, and with none it runs silent
  *(seen, not traced)*. It has no MIDI music to give the SB16's
  MPU-401. Without a `[DIGITAL]` part the game says
  "Config file missing"; with a card its sound driver looks for and
  doesn't find, it waits *(seen, not traced)*.
- **Its sound**, music and speech, plays at the launcher's master
  volume.
- **The mouse** is the game's pointer, which it draws itself: a click
  to walk and to move a talk on. **The keyboard** goes to the game as a
  PC's would (its own IRQ 1 handler reads the keys): Down moves the
  title menu's choice.
- **Quitting** the window asks first, as anything since the game was
  last saved would be lost.

### In the launcher

The [launcher checklist](../../../../launcher-integration.md#checklist)'s
items, for Fable:

- **Game details:** `src/engines/dos/metadata/fable.ini`, from the
  program's credits, its title screen and its CD's files.
- **Icon:** `FABLE.EXE`, a DOS program, has none; the CD's Windows
  program, `FABLE.EXW`, and its `AUTORUN.EXE` have icons, and the import
  copies them into `CD/`: the launcher takes the first it finds
  (`iconCandidates`).
- **Name and window title:** "Fable", English, 1.00E (`titleInfo`).
- **Verify Game Files:** the install's files by their signatures,
  `HMIDRV.386`, and the CD's files the game reads as it plays (`DISK.ID`,
  `SPEECH.DAT`, `DECORS.DAT`, `SOUNDS.DAT`, `TITLE.DAT`, `TITLE.WAV`,
  `PRESENT.IMX`, `INTRO.IMX`, `OUTRO.IMX`) by their sizes.
- **Saves and backups:** what the game writes, its `FABLE.CFG` and its
  saved games (the install's `SAVEGAME` folder), goes under the saves
  folder (`saves/C/...`), the machine's folder for what's written.
- **Remapping controls:** none; the keyboard and the mouse go to the
  game as they are, so there are no Game Controls.
- **The game's own controls:** it has no key set-up of its own
  (`NativeControls::kLauncherOnly`).
- **Discs Needed, import and the CD:** `missingParts`, `planImport` and
  `addToImport`, above.
- **Continue Game:** with Keep the Machine on Quit, the machine kept on
  quitting ([the engine](../../README.md#continue-game)); the game's own
  saves load only from its Restore Game, which the launcher says.
- **Manual pause and frame rate:** not offered, with the reasons the
  launcher shows: Pause/Break hasn't been checked with it (it stops
  when its window loses focus); and the game sets its own pace, by the
  machine's timer and the VGA's retrace.
- **Several games:** the engine is for several (`runsSeveralGames`).

## This folder

| Page | What's in it |
|---|---|
| This page | The release, where it stands, how to use it |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva differs from the game on a PC |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out |

## Terms

- **HMI's driver:** `HMIDRV.386` and `HMIDET.386`, the sound library the
  game's sound goes through, set up by `FABLE.CFG`.
- **`DISK.ID`:** a file at the CD's top naming the release, which the
  import looks for.

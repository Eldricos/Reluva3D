# Fable: testing

## Automated checks

### Unit tests

`tests/engines/dos/unit/`, a file per topic, each a suite
`dos.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `dos.unit.detection` | The engine registered; an empty folder not taken for a game |
| `dos.unit.fable` | The import from a folder of the CD's files made in the test (the install's files, the program renamed, every top file into `CD/` in name order, not its folders), and refused for another release's `DISK.ID` or a missing file; from the CD's image, made with `tests/support/iso_writer.h`, its files taken from its sectors; the CD added to an install's import once, only Fable's; what's missing without the CD's files; Verify Game Files naming a program that isn't the release's; the machine's drives, label, program and SB16, and the `FABLE.CFG` written apart naming HMI's SB16 driver (E018h at 220h, IRQ 5, DMA 5), keeping the install's `[PROGRAM]`, or the release's without one; the Pro's, Pro 2's, 2.0's and no card's `[DIGITAL]`; the machine's settings, each value and those not known, instruments that can't be read, and the options offered |

The machine's parts are checked by `common.unit.dos_machine` and the
other suites [the DOS machine](../../../../common/dos/machine.md#sources-and-checks)
lists.

### The basic engine test

`dos.engine` (`tests/engines/dos/engine.cpp`), without the game's
files: an install of its own, with a DOS/4GW program built in the test
(`tests/support/le_writer.h`) as its `FABLE.EXE` and an empty `CD/`,
played through the engine as the launcher plays it, on a headless
system. The program sets mode 13h, fills its screen with a colour it
sets, says "done" and ends with error 3; the record
(`data/engine-record.txt`) holds the engine's message, with what the
program said, the screen's size, a frame shown, the system's pointer
shown again, and the settings written.

### The game-files test

With your own copy, as Reluva imports it (the install, with the CD's
files in `CD/`):

```bash
RELUVA_FABLE=<the game's folder> ctest --test-dir build -R dos.fable
```

`tests/engines/dos/gamedata-fable.cmake`, a step each; each play step
runs a script of `tests/engines/dos/scripts/fable/` with
`reluva-tool dos play`, and checks the settings written apart name the
SB16's driver. A script's `listen` step records the sound since the
last one: its checksum, and how many of its frames aren't silent. The records are in `tests/engines/dos/data/gamedata/1.00E/`:
each step's output's checksum, which holds every picture's.

| Step | What it plays |
|---|---|
| `release` | The release detected |
| `title` | The logos, the story's pages, the title menu, and the sound to there: its music |
| `new-game` | New Game, by the mouse; the first scene's talk, spoken, to the hero's replies; the game's pointer drawn under the host's; a reply chosen, the old man's answer, and the hero free to walk ("Walk to"); the sound of the talk and of the answer |
| `keys` | Down on the title menu, through the game's own keyboard handler |
| `restore` | Restore Game's panel, by the mouse |
| `kept` | Into the introduction with Keep the Machine on Quit, quit (not asked), continued with `--resume`: the title at 65 seconds of the machine's time the same as the `title` step's, played in the same step; the machine in `machine.state`, beside the drive's writes |

Each takes about 15 seconds; the pictures, and each `listen`'s sound as
a WAV file, are left in `build/gamedata/dos.fable/<step>/`.

### What the automated checks don't cover

- **How the sound sounds**: the checksums say it's the same as when
  the records were made, not that it's right. The music and speech
  have been looked at as levels and spectra only, not heard.
- **A whole playthrough**, past the first scene, saving and restoring.
- **The window**: its scaling, the pointer over it, focus lost and
  back, quitting from the window.

### Other cards

The steps run on the SB16. Fable's title on the others, by hand:

```bash
reluva-tool dos play <game> <saves> tests/engines/dos/scripts/fable/title.txt --set dos_sound_card=sbpro
```

Its music plays on the Pro 2, the Pro and the 2.0 at the SB16's level,
and with `none` the title menu comes up silent (December 2026).

## A playthrough by hand

None yet. To check by hand: import the game from its CD, play from the
title menu into the first scene, listen to the music and the talk,
choose a reply, walk; quit from the window and see it asks.

## Last checked

December 2026: the game-files test's steps, on the English 1.00E CD and
its install, headless.

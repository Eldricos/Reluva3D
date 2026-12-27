# Drafting a DOS game's record

## What it is

`reluva-tool dos draft` takes a DOS game Reluva doesn't list and makes
a developer's start on adding it: what its programs are, which one is
likely the game, the files that would tell its release, what the
[DOS machine](../../common/dos/machine.md) made of it in a short run,
and the record's parts to finish. It's item D17 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

It's a developer's tool only. Players see listed games, each detected,
documented and tested as the
[launcher checklist](../../launcher-integration.md#checklist) asks; a
program Reluva doesn't list isn't offered to run, as the plan's
[Decisions](../../expansion-plan.md#decisions) have it.

## Using it

```bash
reluva-tool dos draft <game folder> <out folder> [--program <path>] [--seconds <n>] [--label <volume>]
```

The game folder is an install, a `CD` folder in it holding the disc's
files where it has one, as an import keeps them. The out folder gets:

| File | What's in it |
|---|---|
| `DRAFT.md` | The programs and what each is, the disc images, the run, and what's left to do |
| `record.cpp` | A variant table with the drafted signatures, and the drives and program for `hostOptions` |
| `<id>.ini` | The game's details, every fact still to find and source |
| `screen.png` | The screen at the run's end, if it drew one |
| `writes/` | What the game wrote as it ran; the game's folder is never written |

- **The programs**: each .EXE, .COM and .EXP file, as
  [the classifier](../../common/dos-programs.md) has it, and whether the
  machine runs it (an LE or LX program).
- **The game's program**: `--program`, or the one the machine runs that
  isn't named as a setup, an installer, a sound set-up or an extender
  is, at the top before in a folder, then the largest. The id and title
  come from its name, to be put right.
- **The signatures**: the program's, and the install's four largest
  other files, by detection's MD5 of their first 5000 bytes and their
  size. A `CD` folder's files are left out: they tell the disc, not the
  release installed.
- **The run** (`--seconds`, 10 by default; 0 for none): at 50 million
  instructions a second, with a Sound Blaster 16 and an MPU-401, drive
  C: the folder and D: the `CD` folder (`--label` its volume label) or
  the first disc image; how it ended, what it wrote to the console, what
  it asked for that the machine doesn't support, its frames, its sound,
  and a crash report if an exception ended it. The same folder gives
  the same draft.

Not supported:

- **Choosing among releases**: a draft is one variant; a second release
  is drafted from its own folder and the two put together by hand.
- **Real-mode games**: listed as not run, as the machine doesn't run
  them yet (phase 5).
- **Writing the game's settings**: a game that needs its setup's file
  (Fable's `FABLE.CFG`) says so in its run; the record writes it.

## Sources and checks

- **Where the facts come from:** Reluva's own: the record's form is the
  dos engine's (`fable/fable.cpp`), detection's hash is
  `kDetectionHashBytes`'s, and the names taken not to be the game's are
  common ones of the time's setups and extenders.
- **Confidence:** the choice of program and the drafted title are
  *(guessed)*, for a developer to check; the rest is what the files and
  the run show.

`dos.unit.draft` checks it on a game made in the test: the game's
program chosen over its setup's and a tool's in a folder, a .COM program
listed as not run, the signatures in order with the `CD` folder's left
out, a program named for it, a short run's code and console text, the
three files' contents, and a folder with no program the machine runs.
Drafting Fable's own files gives its record's signatures, and the run
stops at its settings file, which its record writes.

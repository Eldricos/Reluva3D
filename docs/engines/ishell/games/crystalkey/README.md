# The Crystal Key

An adventure by Earthlight Productions, published by DreamCatcher
Interactive in 1999 on two CDs. Game id `crystalkey`, run by
[the iShell engine](../../README.md).

## Releases

| Release | Program | Documents | State |
|---|---|---|---|
| English 1.1, Windows, two CDs (USA) | `The Crystal Key v11.exe`, 172,032 bytes, dated 22 November 1999 | `Content/MEDIADB.DBB`, 2,086,270 bytes | Plays from start to end |

A folder with other versions of these two files is taken for an unknown
release.

## Where it stands

Playable. It has been played from a new game to its winning ending without
a window, by `reluva-tool ishell play`: every world, the puzzles on the
way, and saving and restoring between them. It has been compared in part
with a recording of the original ([TESTING.md](TESTING.md#last-checked)).
No person has played it through yet.

The launcher can go on from a saved game, check the game's files, pause
it and cap its frame rate. What comes next is in [PLAN.md](PLAN.md).

## Using it

Use *Import Game...* and choose one of these, or a folder holding them:

- both CDs: the discs, copies of them, or their images (`.cue` with its
  `.bin`, or `.iso`);
- an installed copy and both CDs.

With one CD, the launcher asks for the other. The two CDs are enough: the
files that only an install has are unpacked from CD 1's `Setup.exe`. An
install alone can't be played, as it left most of the game on the CDs.
Neither QuickTime nor a CD in the drive is needed afterwards.

The import takes about 1 GB. A CD copied to a folder has to keep its long
file names (`102_Jung`, not `102_JUNG~1`).

## This folder

| Page | What's in it |
|---|---|
| This page | The game's releases, where it stands, how to add it |
| [formats/](formats/) | The game's own files, a page each: [what is where on the CDs and in an install](formats/files.md), [the archive of documents](formats/mediadb.md), [the documents](formats/documents.md), [tables](formats/tables.md), [pointers](formats/cursors.md), [scenes](formats/scenes.md), [the tables of moves](formats/moves.md) |
| [systems/](systems/) | How it plays: [the runtime](systems/runtime.md), [commands](systems/commands.md), [drawing](systems/drawing.md), [looking around](systems/panorama.md), [controls](systems/controls.md), [mods](systems/content.md), [translations](systems/translation.md) |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

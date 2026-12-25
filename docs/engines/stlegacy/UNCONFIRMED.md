# Star Trek: Legacy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **No disc is needed to play.** `Legacy.exe` 1.0 marks its CD-ROM
  drives at start-up and nothing reads the marks; no file of the game
  checks a disc. So an installed folder is added alone, without *Discs
  Needed*. Settled by the game running from a folder with no disc in the
  drive ([systems/game-files.md](systems/game-files.md#where-the-game-looks)).

## Seen running, not traced in the code

None yet.

## Inferred

- **A patched install is 1.0's with the patch's files over it.** The
  1.1 and 1.2 releases are recognised, and the game-files test's 1.1 and
  1.2 records were made, on folders built that way, from the patches'
  setup databases (their File, Component and Directory tables), not on an
  install a patch made. 1.2 adds `STLegacy_1.2_Notes.txt` beside the
  program, so it's offered under *Manual and Documents* there. Settled by
  an install patched on Windows: its files' signatures, its file count
  (14,529 for 1.1, 14,530 for 1.2), and whether a patch removes anything
  ([systems/game-files.md](systems/game-files.md#telling-releases-apart)).
- **The game never reads `DirectX/`.** Neither `Legacy.exe` nor
  `NetworkManager.dll` names the folder or its setup, so an import leaves
  it out; a path the program builds as it runs can't be ruled out that
  way. Settled by the game running from an import
  ([systems/game-files.md](systems/game-files.md#importing-it)).

## Guessed

- **Other editions keep the same file names,** so the German edition and
  Direct2Drive's download are found as an unknown release. Settled by
  either's files ([systems/game-files.md](systems/game-files.md#editions-not-seen)).

## Settled

None yet.

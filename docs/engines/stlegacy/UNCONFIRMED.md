# Star Trek: Legacy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **No disc is needed to play.** `Legacy.exe` 1.0 marks its CD-ROM
  drives at start-up and nothing reads the marks; no file of the game
  checks a disc. So an installed folder is added alone, without *Discs
  Needed*. Settled by the game running from a folder with no disc in the
  drive ([systems/game-files.md](systems/game-files.md#where-the-game-looks);
  [to record](research/to-record.md#3-starting-the-menu-and-the-movies)).
- **The missions load as the probe loads them.** The mission probe,
  `reluva-tool stlegacy mission`, loads a mission's script, calls its
  `ScriptExtendInterface` with the interface and version 0x54, loads its
  rules, then calls `ScriptInit`, in the order `Legacy.exe` 1.0's code
  does, and makes each of the interface's methods pop what the program's
  code pops. All 19 pairs run that way without a fault, but the program
  itself hasn't been seen loading one. Settled by the hosted program
  loading a mission (phase 4;
  [systems/running.md](systems/running.md#the-missions-interface)).
- **The movies play as Bink's stand-in plays them.** The program's movie
  thread waits on `BinkWait`, decodes with `BinkDoFrame`, ends a movie
  when the `BINK` structure's `FrameNum` (+0xc) equals `Frames` (+8), and
  copies each frame in its texture's format, by its code (0x45b410,
  0x45b850); the stand-in counts `FrameNum` from 1 to match, and none of
  it has run, as the start ends before a movie. Settled by the hosted
  program playing its intros
  ([systems/running.md](systems/running.md#binks-10)).
- **D3DX9's matrices are D3DX's.** Reluva's 7 matrix functions and
  `D3DXVec3Project` give the forms Microsoft's documentation gives, in
  single precision; whether D3DX's last bits are the same isn't known,
  and none has been called yet. Settled by recording the original's
  cameras ([to record](research/to-record.md))
  ([d3dx9.md](../../common/x86/d3dx9.md)).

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
  ([systems/game-files.md](systems/game-files.md#telling-releases-apart);
  [to record](research/to-record.md#1-the-machine-and-the-release)).
- **The game never reads `DirectX/`.** Neither `Legacy.exe` nor
  `NetworkManager.dll` names the folder or its setup, so an import leaves
  it out; a path the program builds as it runs can't be ruled out that
  way. Settled by the game running from an import
  ([systems/game-files.md](systems/game-files.md#importing-it)).

- **Reluva's MSVCP71 is laid out as the game needs.** Each size and field
  the game's code touches was measured from it, and its start runs on the
  DLL as far as on the game's own `msvcp71.dll`, opening the same files;
  but `istringstream`'s and `ostringstream`'s sizes, and the parts of
  each class the game doesn't touch, are Reluva's
  ([msvcp71.md](../../common/x86/msvcp71.md#the-layouts)). Settled by the
  hosted program playing on it, or by the game's code that builds those
  streams.

- **The Windows calls answer as the program needs.**
  Where Windows would run something, show a box or change the desktop
  (`ShellExecuteA`, `system`, the file boxes, `SetSystemCursor`), the
  stand-ins do none of it and answer as Microsoft documents a failure, a
  cancel or a success; the program's code ignores each answer or carries
  on without it, by its code at each call
  ([systems/running.md](systems/running.md#what-the-program-calls)). Of
  them only `SetSystemCursor` has been called so far. Settled by the
  hosted program reaching the others: its web page, the map editor's
  boxes, a crash's report.

- **`MadDocSoftware.bik` is checked for its length.** The program calls
  `exit(0)` if it has fewer than 1,200 frames (0x45bdde), which reads as
  a check that the file wasn't replaced; the release's has 1,235, so it
  doesn't matter for play. Settled by the game's movies played
  ([systems/running.md](systems/running.md#binks-10)).

## Guessed

- **Bink's surface types beyond 3, 5 and 13.** The stand-in numbers
  BINKSURFACE24 to 565, YUY2 and UYVY as RAD's API is described; only
  3, 5 and 13 have been seen working on a binkw32.dll (Murder on the
  Orient Express's), and the program only ever asks for its texture's,
  A8R8G8B8 (5) first. A format the stand-in doesn't know copies nothing.
  Settled by the hosted program on a card without A8R8G8B8 textures, or
  by the original's frames recorded
  ([bink.md](../../common/x86/bink.md)).

- **`EnumFontsA` lists only `System`.** The map editor asks for
  `bkant` and scales that font's height (0x5f8cae, its callback
  0x5f8a80); Reluva draws every face in one font, which it lists as
  `System`, so the editor keeps its window's font. Whether Windows has a
  face of that name isn't known. Settled by the map editor running on
  Windows ([systems/running.md](systems/running.md#what-the-program-calls)).

- **Other editions keep the same file names,** so the German edition and
  Direct2Drive's download are found as an unknown release. Settled by
  either's files ([systems/game-files.md](systems/game-files.md#editions-not-seen)).

## Settled

None yet.

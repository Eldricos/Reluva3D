# Star Trek: Legacy: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No DirectX setup.** The original's setup runs Microsoft's DirectX
  setup from the install's `DirectX/` folder once it has copied the game.
  Reluva stands in for DirectX itself, so *Import Game...* leaves that
  folder out ([systems/game-files.md](systems/game-files.md#importing-it)).
- **The DVD's import copies the files and nothing else.** The setup
  also writes `ProductLanguage` (`EN`) under HKLM `Software\Bethesda
  Softworks\Legacy\Settings`, makes the Start menu's shortcuts, records
  the product with Windows Installer and runs DirectX's setup. Reluva
  does none of these; the launcher offers the documents the shortcuts
  lead to ([systems/game-files.md](systems/game-files.md#importing-it)).
- **Any other release is taken, as an unknown one.** A folder holding
  `Legacy.exe`, `NetworkManager.dll` and `db.pak` whose files match no
  release Reluva knows (by those three and `I AM AN ENGLISH FILE.txt`) is
  still added and imported, said to be an unknown release
  ([systems/game-files.md](systems/game-files.md#recognising-it)).

- **Damaged data is refused, not read on.** A `db.pak` that doesn't
  start `MDPK`, or whose offsets run past its end, is refused, where the
  program checks nothing ([formats/pak.md](formats/pak.md#in-reluva)).
  An ODF `#include` with no name in quotes after it is an error, where
  the program faults on it; an include of a file being read already is
  passed over, where the program would recurse until its stack ran out
  ([formats/odf.md](formats/odf.md#in-reluva)). No game file has any of
  these.

## Bugs fixed

- **An ODF key's blanks are walked back only to its line's start.** The
  program walks back over the spaces and tabs before an `=` with no stop
  (0x62e100), past the line's start on a line of only blanks and `=`.
  No game file has such a line ([formats/odf.md](formats/odf.md#in-reluva)).

## Not yet as the original

- **The game isn't played yet.** Started, it says so. What comes next is
  in [PLAN.md](PLAN.md#phases).
- **No patches applied.** Reluva can't read the official patches 1.1 and
  1.2 yet; an install is patched on Windows first.
- **Verify Game Files only finds a missing file,** of the three detection
  knows the game by: not a damaged one, which makes the folder an unknown
  release, nor the rest of the install, until the setup's own hashes are
  used for it, in phase 6's second slice
  ([systems/game-files.md](systems/game-files.md#checking-it)).
- **Maps only as the install has them.** Reluva reads a map in binary
  mode, with a multiplayer description of version 5, not a saved game;
  the program also reads text mode, older descriptions and saved games.
  The install has none of them ([formats/sol.md](formats/sol.md#in-reluva)).

## Additions outside the game

- `reluva-tool stlegacy verify`, Verify Game Files from the command line
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
- `reluva-tool stlegacy pak`, `odf`, `xml`, `headers`, `config` and
  `tables`, which read and check every file of the game's text-like data
  ([systems/game-files.md](systems/game-files.md#reading-the-games-data)).
- `reluva-tool stlegacy spr`, `maps` and `models`, which read and check
  every sprite table, map and model.
- The data viewer, `reluva-viewer`, and `reluva-tool stlegacy pages` and
  `page`: the game's files shown a page for each kind, drawn by Reluva,
  not as the game draws them ([systems/viewer.md](systems/viewer.md)).
- `reluva-tool stlegacy start`, how far the program's start gets in the
  x86 interpreter, and `reluva-tool stlegacy mission`, the missions' DLLs
  run against the game's objects made up: probes, not play
  ([systems/running.md](systems/running.md#in-reluva)).

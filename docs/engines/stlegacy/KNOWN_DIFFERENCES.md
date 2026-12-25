# Star Trek: Legacy: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No DirectX setup.** The original's setup runs Microsoft's DirectX
  setup from the install's `DirectX/` folder once it has copied the game.
  Reluva stands in for DirectX itself, so *Import Game...* leaves that
  folder out ([systems/game-files.md](systems/game-files.md#importing-it)).
- **Any other release is taken, as an unknown one.** A folder holding
  `Legacy.exe`, `NetworkManager.dll` and `db.pak` whose files match no
  release Reluva knows (by those three and `I AM AN ENGLISH FILE.txt`) is
  still added and imported, said to be an unknown release
  ([systems/game-files.md](systems/game-files.md#recognising-it)).

## Bugs fixed

None yet.

## Not yet as the original

- **The game isn't played yet.** Started, it says so. What comes next is
  in [PLAN.md](PLAN.md#phases).
- **No import from the DVD.** Its files are in the setup's cabinets,
  which Reluva can't read yet: the game is installed with the DVD's own
  setup, then its folder added or imported
  ([systems/game-files.md](systems/game-files.md#importing-it)).
- **No patches applied.** Reluva can't read the official patches 1.1 and
  1.2 yet; an install is patched on Windows first.
- **Verify Game Files only finds a missing file,** of the three detection
  knows the game by: not a damaged one, which makes the folder an unknown
  release, nor the rest of the install, until the setup's own hashes can
  be read ([systems/game-files.md](systems/game-files.md#checking-it)).

## Additions outside the game

- `reluva-tool stlegacy verify`, Verify Game Files from the command line
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
- `reluva-tool stlegacy start`, how far the program's start gets in the
  x86 interpreter, and `reluva-tool stlegacy mission`, the missions' DLLs
  run against the game's objects made up: probes, not play
  ([systems/running.md](systems/running.md#in-reluva)).

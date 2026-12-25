# Star Trek: Legacy: testing

## Automated checks

### Unit tests

`tests/engines/stlegacy/unit/`, a file per topic, each a suite
`stlegacy.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `stlegacy.unit.detection` | Recognising the game's releases: each by its own signatures alone, a folder half patched or without the English marker as an unknown release, its files in any case, a folder lacking one of the three as not the game; the table; what the launcher says of it (each known release's title and an unknown one's, icon, documents, the reasons for what isn't offered); Verify Game Files naming a missing file |
| `stlegacy.unit.import` | Importing a made-up install: everything but the top `DirectX/`, in any case, a deeper `directx` folder and a `DirectX.txt` kept; the copy found again, and passing Verify Game Files; an unknown release's warning; the DVD, as files, as an image with its long names in the primary volume (as the one seen has them) and as one with them in Joliet's beside 8.3 ones, waiting for the installed folder, and what *Add Installed Game...* takes and refuses |

The known releases are checked by their signatures, given to detection
as a lookup: the game's own files are never in the tests.

### The basic engine test

`stlegacy.engine` (`tests/engines/stlegacy/engine.cpp`), without the
game's files. It makes a small install of its own (the three files
detection knows, an English marker, a few data files, and a `DirectX/`)
and takes it through what the launcher does: *Add Game...* (an unknown
release, as its files aren't the game's), the window title, *Import
Game...* (what is copied, `DirectX/` left out, the notes), the import run
and the copy found again and verified, and starting it, which ends at
once with the reason. What happens is checked against its record
(`data/engine-record.txt`). It also runs *Verify Game Files* on that
install, whole, then without `db.pak`.

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest: its
details and known-issues page, its controls (*Not reviewed*), the
reasons for Continue Game, pause and the frame cap, its documents, its
icon, its name without files, and Verify Game Files on an empty folder.

### The game-files test

Point `RELUVA_STLEGACY` at an install, or Reluva's import of one (the
folder holding `Legacy.exe`), or add the game in the launcher. Then run
the steps labelled `gamedata` (`tests/engines/stlegacy/gamedata.cmake`):

```bash
RELUVA_STLEGACY="/path/to/Star Trek Legacy" ctest --test-dir build -L gamedata -R stlegacy
```

Without the variable or a launcher entry the steps show as skipped.

| Step | What it runs |
|---|---|
| `stlegacy.gamedata.release` | What the game is (`detect`), and Verify Game Files (`stlegacy verify`) |
| `stlegacy.gamedata.import` | What *Import Game...* would copy (`import`, with no destination): every file but `DirectX/`'s, counted against the folder's own |

Each record (`tests/engines/stlegacy/data/gamedata/<release>/`) holds the
output's checksum and a summary line: 1.0's says 14,489 files to copy,
the install's 14,529 less the 40 in `DirectX/`. The import step checks
that count against the folder's own without recording the folder's, so
an import of the install, which has no `DirectX/`, passes with the
install's records.

- **What they were made on.** 1.0's, a fresh install of the DVD that was
  never run: the game may write into its folder as it runs (where
  `myconfig.cfg` goes isn't traced), which would change the import
  step's. 1.1's and 1.2's, the 1.0 install with each patch's files laid
  over it by hand, as no install a patch made was at hand
  ([UNCONFIRMED.md](UNCONFIRMED.md#inferred)).
- **Another release** (an edition not seen, or a changed file) gets the
  records' folder `unknown-release`, and none is committed: keep a
  baseline of your own, from the command line (`RELUVA_GAMEDATA_RECORDS`
  and `RELUVA_GAMEDATA_UPDATE=1`) or with the Tests window's *Make my
  baseline*, each found only the way it was made
  ([DEVELOPMENT.md](../../DEVELOPMENT.md#the-tests-window)). The same
  goes for a played install.
- **Seen to fail:** the import step, and `stlegacy.unit.import`, with
  `DirectX/` taken out of the import's skip list.

### What the automated checks don't cover

- **The launcher's own windows:** the Import window with the DVD's plan
  and its *Add Installed Game...*, the details panel, the icon as drawn.
- **Installs a patch made**, on Windows, and the editions not seen.
- **Everything of playing**: focus, pause, display, mouse, sound and
  screenshots wait for the game to run.

## A playthrough by hand

To come with the game's playing. Until then, with the game's own files:

1. `reluva --hash` on `Legacy.exe`, `NetworkManager.dll`, `db.pak` and
   `I AM AN ENGLISH FILE.txt`: the signatures in
   [systems/game-files.md](systems/game-files.md#telling-releases-apart).
2. `reluva --detect` (or `reluva-tool detect`) on the install: its release.
3. `reluva-tool import` on it, without a destination: 14,489 files for
   1.0, no `DirectX/`; then with one, and the copy compared with the
   install and detected again.
4. `reluva-tool import` on the DVD's files and on the folder holding its
   image: no files, and the note to install it.
5. In the launcher: *Add Game...*, *Scan for Games* and *Locate Game* on
   the install; *Import Game...* on it and on the DVD; the icon, the
   details panel and *Verify Game Files*; *Start*, which shows the reason
   it can't be played.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English 1.0, 1.1, 1.2 | Linux | Steps 1 to 4 of [A playthrough by hand](#a-playthrough-by-hand), on a fresh install of the DVD, the DVD's files and image, and folders made of the install with each patch's files laid over it (1.1, 1.2, one with 1.2's `Legacy.exe` alone, one without the English marker: both an unknown release); the 1.0 install imported, 14,489 files and 3,326,444,911 bytes, the same sizes and a sample of 205 files' MD5s as the install; the game-files test on 1.0, 1.1 and 1.2, on a copy of the 1.0 install without `DirectX/`, as an import leaves it, and on the folder with 1.2's `Legacy.exe` alone, with records of its own. The launcher's windows (step 5) weren't tried |

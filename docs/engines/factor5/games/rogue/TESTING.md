# Rogue Squadron 3D: testing

## Automated checks

| Test | What it checks |
|---|---|
| `factor5.unit.detection` | An install recognised and verified, data files cut short found, and the CD's files found in an install, beside it and by its setting |
| `factor5.unit.host` | The machine the program runs on: its drives, the CD's label, the save folder, the libraries that answer it, and what's said when it can't be started |
| `factor5.unit.import` | Imported from a copy of the CD, from its image, from the folder it's in, and from an install; what's made compared file by file |
| `factor5.engine` | A made-up CD's image imported, recognised, complete and verified |

There's no game-files test yet ([PLAN.md](PLAN.md#phases)).

## A playthrough by hand

None yet: the checklist comes with the game.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.3 | Linux, no sound or window | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English 1.3 | Linux, no window | With `reluva-tool import`, from the CD's image, from the folder it's in and from an install with the image added: every file the game has in a retail install made, byte for byte (the installer's, the registration's and the website's programs left out), and the CD's two bundles. What was made is recognised as 1.3, its files verified, and its icon found; the same with two files cut short and one deleted names those three |
| December 2026 | English 1.3 | Linux, no sound or window | `reluva-tool factor5 host` on that import: the opening, the front end, a pilot made and loaded by the next run, and four minutes of the first mission ([systems/hosting.md](systems/hosting.md#in-reluva)) |

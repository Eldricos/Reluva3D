# X-Wing Alliance: testing

## Automated checks

| Test | What it checks |
|---|---|
| `xwing.unit.detection` | An install recognised and verified; the CDs told apart, and found in an install, beside it and by its settings |
| `xwing.unit.import` | Imported from copies of the CDs, from their images, from a folder of both images, and from an install; what's made compared file by file |
| `xwing.engine` | Made-up CDs' images imported, recognised and complete |
| `common.unit.drives`, `common.unit.windows` | The calls added to the emulator for the game: `_hread`, `GlobalReAlloc`, `ShowWindowAsync`, `CreateDCA`, `SetTextCharacterExtra`, a timed vertical blank |

There's no game-files test yet
([PLAN.md](PLAN.md#phases)).

## A playthrough by hand

None yet: the checklist comes with the game.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.0 | Linux, no sound or window | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English 1.0 | Linux | Imported from both CDs' images: every file the game has in a retail install made, byte for byte (the installer's and the launcher's own left out), and every file of the CDs' `WAVE/` and `MOVIES/` |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing host` on that import: the front end, the campaign's first mission and a skirmish, 50 seconds each ([systems/hosting.md](systems/hosting.md#in-reluva)) |

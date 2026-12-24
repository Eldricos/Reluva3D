# Star Wars: Starfighter: testing

## Automated checks

| Test | What it checks |
|---|---|
| `starfighter.unit.detection` | An unknown release found by its files' names; other folders left alone |
| `starfighter.unit.host` | A made-up program and its libraries loaded in order and in their places, and run; leaving by `exit`; the registry's values |
| `starfighter.unit.import` | A made-up CD, its image and an install imported; a CD preferred to an install; a copy with files missing refused; another game's cabinet left alone |
| `starfighter.unit.packfile` | A packfile's directory read, and damaged ones refused |
| `starfighter.engine` | A made-up image imported, recognised and verified |
| `starfighter.gamedata.*` | With the game's files: the release, every file against the release's MD5s, the three packfiles, and an import |

The game-files steps take the install's folder from `RELUVA_STARFIGHTER`;
`import` also needs `RELUVA_STARFIGHTER_CD`, the folder with the CD or its
image. They skip without them.

The stand-ins the game needed are tested with the emulator
([windows.md](../../common/x86/windows.md#sources-and-checks)). Planned,
with the phases of [PLAN.md](PLAN.md#phases): each format's reader, and the
retail program run to the menus and through mission 1's start.

### What the automated checks don't cover

How the ship handles, whether a mission can be won, and whether the sound
is right to the ear.

## A playthrough by hand

None yet: the checklist comes with the game.

### Running the program without a window

This starts a game, names it `AB`, and goes into mission 1, with a picture
every two seconds. The times are for a machine like the one below; a slower
one needs later keys.

```bash
reluva-tool starfighter host <game folder> -seconds 62 -shots <folder> -write <folder> -keys "9:esc,12:esc,15:enter,21:enter,23.5:enter,26:enter,28.5:a,29.5:b,31:enter,35:enter,39:enter,43:enter,47:enter,51:enter,55:enter"
```

A second run with the same `-write` folder finds the save.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English (US) 1.0 | Linux, no window | The import from the CD's image, recognised and verified, by `reluva-tool` ([game-files.md](systems/game-files.md#sources-and-checks)); not from the launcher's window |
| December 2026 | English (US) 1.0 | Linux, no window or loudspeaker | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English (US) 1.0 | Linux, no window or loudspeaker | `reluva-tool starfighter host`: menus, a save and its reload, mission 1's start and flight, leaving ([running.md](systems/running.md#sources-and-checks)) |

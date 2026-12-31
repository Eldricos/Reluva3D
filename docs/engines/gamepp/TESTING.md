# Game++: testing

## Automated checks

### Unit tests

`tests/engines/gamepp/unit/`, a file per topic, each a suite
`gamepp.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `gamepp.unit.detection` | An install recognised as an unknown release, neither CD taken for one, Verify Game Files, an archive cut short |
| `gamepp.unit.host` | What the hosted program is given to start with; its script commands named, and their calls told of, on a made-up program |
| `gamepp.unit.import` | The game imported from copies of its CDs in either order, from their images, and from an install; what each lacks |
| `gamepp.unit.maps` | A landscape's four maps read, and damaged ones |
| `gamepp.unit.model` | Models of every version and animations read; poses, weights, levels of detail; damaged ones |
| `gamepp.unit.rpk` | Archives read, and damaged ones refused |
| `gamepp.unit.script` | A script read and listed as text, with names and without; damaged ones |
| `gamepp.unit.text` | Fonts, texts and properties read, and damaged ones |

`gui.unit.library_maintenance` checks the game's details, name, icon,
documents and the reasons it gives for what isn't offered.

### The basic engine test

`gamepp.engine` (`tests/engines/gamepp/engine.cpp`), without the game's
files: a small install of its own, recognised and started, which says it
can't be played yet; then every page of the data viewer, with made-up
files of each kind. Its record is `data/engine-record.txt`.

### The game-files test

`gamepp.gamedata.<step>` (`tests/engines/gamepp/gamedata.cmake`), with
`RELUVA_FORCECOMMANDER` naming the game's folder, or the launcher's entry
for it; skipped without either. The records are in
`tests/engines/gamepp/data/gamedata/`, for `english-1.0`.

| Step | What it records |
|---|---|
| `release` | What the game is |
| `archives` | Every file in both archives read: how many, and a checksum of each kind's |
| `contents` | Every file whose contents are known read, and what they hold counted; every script listed, with its commands' names and without |
| `media` | Every cut scene and all the music decoded: their lengths and a checksum of each. It needs the cut scenes, which an import has |
| `viewer` | A checksum of the data viewer's pages |
| `host` | The retail program run for 10 seconds: the script commands it registers, and the first its scripts call |

### What the automated checks don't cover

How the game looks in the launcher, the viewer in a window and what it
plays, and the hosted program past its first
seconds.

## A playthrough by hand

- *Add Game...* with the install's folder: the game is listed as Star
  Wars: Force Commander, version 1.0, English, with its icon.
- *Verify Game Files* passes; *Manual and Documents* opens all three.
- Started, it says the game can't be played yet, and the launcher goes on.
- *Import Game...* with a CD, a copy of it or its image's folder asks for
  the other CD; with both, it imports the game, which *Verify Game Files*
  then passes, and there's no *Missing Content*. *Add Game...* with a CD
  offers the same.
- `reluva-tool gamepp host <the import> -seconds 200 -follow <file>`, with
  actions added to the file as it runs (`click 300x182`, a key, `shot
  <file>`): the menus, a new player, and Campaign, into Desert Training. A
  point is 1.25 times the picture's
  ([systems/hosting.md](systems/hosting.md#the-mouse)).
- `reluva-viewer <the game's folder>`: every page, with its keys
  ([systems/data-viewer.md](systems/data-viewer.md)); a model turned with
  the mouse and animated, a sound and a line of speech played; a cut scene
  played with its sound in step, and a piece of music past its loop.
- An install added with *Add Game...* shows its cut scenes under *Missing
  Content*, until the second CD's are copied into it.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-31 | English 1.0, an install made from the CDs | Linux, under Xvfb | Recognised, and neither CD taken for an install; listed in the launcher with its icon and details; started, it says it can't be played yet. Verify Game Files run on its own, not from the launcher: the install passes, and a speech archive missing or cut short is named. Its documents not opened |
| 2026-12-31 | English 1.0, both CDs' images, their copies, and an install | Linux | Imported from the images with `reluva-tool gamepp import`, not from the launcher's window: 96 files, those of the install the same byte for byte, the 18 cut scenes the second CD's. The import recognised, whole, and with nothing missing; the install shown in the launcher (under Xvfb) as without its cut scenes. The game-files test passes |
| 2026-12-31 | English 1.0, an import | Linux, without a graphics card | The retail program with `reluva-tool gamepp host`, twice from an empty save folder: opening movies, menus, a player made, the campaign's first cut scene, and Desert Training as far as the tutorial's second task. Seen in pictures, not listened to |
| 2026-12-31 | English 1.0, an import | Linux, without a graphics card or a window | Every file of the kinds known read, with none refused. The data viewer's pages looked at in pictures, saved with `reluva-tool gamepp view`; not used in a window, and no sound listened to |
| 2026-12-31 | English 1.0, an import | Linux, without a graphics card or a window | All 18 cut scenes decoded, the same pixels and samples as the game's `Smush.dll` run in an emulator gives, and all 30 pieces of music unpacked. Frames of three cut scenes and both new viewer pages looked at in pictures; nothing listened to |

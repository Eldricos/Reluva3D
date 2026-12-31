# StarCraft: testing

## Automated checks

### Unit tests

`tests/engines/starcraft/unit/`, a file per topic, each a suite
`starcraft.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `starcraft.unit.controls` | The controls as they are, moved to other keys, buttons and chords, and from a controller; letters typed in menus; and all let go when the window is left |
| `starcraft.unit.detection` | An unknown release is said to be one, with Brood War or without, and a folder without the game's files isn't the game |
| `starcraft.unit.formats` | Each reader, on whole and damaged files; the order the archives are looked in; that the CD key's files are known; and Verify Game Files |
| `starcraft.unit.host` | The import, with the CD's file from an image, and from the CD first; where the CD is looked for; with Brood War, either CD or both, each told from the other and offered when missing; the settings kept; that the network is for IPX alone; and a program that can't be loaded, said to be so |

The archives themselves are `common.unit.mpq`'s.

### The basic engine test

`starcraft.engine` (`tests/engines/starcraft/engine.cpp`), without the
game's files: so far, that an empty folder isn't taken for the game,
against its record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_STARCRAFT=/path/to/starcraft ctest --test-dir build -j4 -R '^starcraft\.gamedata' --output-on-failure
```

The folder is one the launcher's import made, with the CDs' files in it.
Without the variable, the launcher's entry for the game is used. Each step
takes a minute or so, `expansion` three.

| Step | What it runs |
|---|---|
| `release` | What the game is (`reluva-tool detect`) |
| `files` | Every named file in the archives read, a language at a time, and by Reluva's reader where its kind has one; every tile of the five tilesets drawn (`starcraft check`) |
| `start` | A new player, the Terran campaign's text and its first mission: ten seconds of it, the game's menu, a save, and the save loaded |
| `terran`, `zerg`, `protoss` | Each campaign's first mission won with the game's own cheat, its scores, and the second mission begun |
| `expansion` | The same for Brood War's three; without Brood War, that it isn't installed |
| `controls` | *Send Message* moved off Enter: Enter does nothing in play, and closes the box that tells of a defeat |
| `network` | Two copies in a game by the local network; cut off for eight seconds, both wait and their keys are the box's; then they go on |

The steps after `files` are the routes of `reluva-tool starcraft
check-play`. The game's clock follows the instructions it runs, its date is
fixed, and it's held at each step of the route, so every run is the same and
a slow or busy machine changes nothing. The two copies take turns, joined in
memory, with no network used.

The install isn't written to. The game runs from a folder of links to its
files, without the maps, players and saves in it, so those don't change the
result; and the files with data from the CD key aren't read by `files`.

A route's record has a checksum of all it printed, with one of the picture
at each place, and the names of the places. If the places are the same and
the checksum isn't, the game went the same way and looked different: compare
`build/gamedata/starcraft/<step>/pictures` with `pictures.previous`. A change
to the emulator's count of instructions moves the clock, and so changes the
pictures too, with nothing broken. The pictures are the game's own, and stay
out of the repository.

The records, in `tests/engines/starcraft/data/gamedata/<release>/`, were made
on Linux: `en-1.05` and `en-1.00`, and with Brood War `broodwar-en-1.05` and
`broodwar-en-1.04`.

### What the automated checks don't cover

Sound: the routes play without it. A real network, a controller, and the
launcher's window. A mission played to its end without a cheat.

## A playthrough by hand

1. Import the install with the CD's image, and start the game: two movies
   play, and Escape or a click skips each.
2. *Single Player*, a new name, and each campaign: its text, its briefing
   with a voice and a moving portrait, and its first mission.
3. Pick units with a box, send them, scroll at each edge of the screen and
   by the small map.
4. Save (F10), quit to the launcher, start again and load.
5. Win a mission: the scores, then the next briefing.
6. A custom game against the computer.
7. *Game Controls*: move a letter, a group and the menu to other keys and to
   a controller; the moved letter still types in a save's name.
8. Pause/Break, and another window over the game: it holds, sound too.
9. On two computers: *Multiplayer*, *Local Area Network (IPX)*, a game made on
   one and joined on the other; both play on while another window is in front.
   Then the network cut for ten seconds, and joined again.
10. With Brood War installed and both CDs imported: *Single Player*,
    *Expansion*, a campaign's first mission; back to the main menu, and the
    same in *Original*. Neither asks for a CD.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-24 | English 1.05 | Linux | Recognised by `reluva-tool detect` |
| 2026-12-24 | English 1.05, and a US CD | Linux | Imported from the install and the CD's image. With no window: each campaign's first mission started; each, and the tutorial, won with the game's cheat; Terran and Protoss saves loaded; a custom game started; paused and let go three times. In the launcher's program: the movies, the menus, a new player by mouse and keyboard, and the question before quitting |
| 2026-12-24 | English 1.05 | Linux | With no window: every mission of the three campaigns and the five Enslavers maps started; six of the campaigns' movies; The Hunters with seven computer players for twenty minutes; the seven speeds measured; music, gamma and speed changed in the options; over 35 missions started in one run; no black picture in 12,314 |
| 2026-12-24 | English 1.05; and 1.00 | Linux | Network games. With no window: two copies of 1.05, and four, stayed in step, and two of 1.00 played; in 1.05, with a tenth of the messages lost, a copy cut off and back, one dropped, and one surrendering. In the launcher's program: two copies, each in a network of its own with a cable between, made, found and played a game |
| 2026-12-24 | English 1.05; and 1.00's programs with an install's `StarDat.mpq` | Linux | With no window: in both, a new player, the tutorial's briefing and mission, its menu by a moved key and a save's name typed; in 1.05, groups, scrolling and speed. Planned imports from the CD, its image and both installs. The readme as a web page |
| 2026-12-24 | English 1.05, and a US CD | Linux | Verify Game Files passes; every named file of the three archives and every map read; a unit, the title screen, the jungle and The Hunters looked at |
| 2026-12-24 | Brood War, English 1.05 and 1.04, and its CD's image | Linux | Recognised. Imported from the install with its CD's image, then the original's CD added; Verify Game Files passes, and all 201 maps are read. With no window, in 1.05: the introduction; every mission of its three campaigns started, each won with the game's cheat; the original's Terran campaign from the same install; custom games on an `.scm` and an `.scx` map; two copies in step in *Expansion*. In 1.04: a mission of Brood War's, its menu, and the original's Terran campaign |
| 2026-12-24 | English 1.05 without Brood War; and 1.00 | Linux | With no window: both started; in 1.05, two copies in step, with a tenth of the messages lost too, and one surrendering |
| 2026-12-24 | English 1.05 | Linux | With no window, beside a recording of the Terran campaign in StarCraft: Remastered: each mission's start, the texts and movies between, a countdown's speed, a mission's opening talk, and the third mission played for its thirty minutes to its own victory, with the cheat against damage ([program.md](systems/program.md#beside-a-recording)) |
| 2026-12-30 | English 1.05 and 1.00; Brood War, English 1.05 and 1.04 | Linux | The game-files test, twice: the same both times. With the boxes left out of `GameProcess::takesCommands`, `controls` and `network` fail |
| 2026-12-31 | English 1.05; and Brood War, English 1.05 | Linux | Added maps, with no window: an installed map packed anew under another name, in the save folder's `maps`, in the game's, and in a new folder inside each, was listed and a custom game started on it; the same with an `.scx` in *Expansion*. Maps of versions 64 and 206 were refused, and one packed by zlib closed the game |

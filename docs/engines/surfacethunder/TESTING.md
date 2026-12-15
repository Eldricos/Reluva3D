# Battleship: Surface Thunder: testing

## Automated checks

### Unit tests

`tests/engines/surfacethunder/unit/`, a file per topic, each a suite
`surfacethunder.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `surfacethunder.unit.mgf` | Reading made-up MGF archives, with and without padding, and refusing damaged ones |
| `surfacethunder.unit.detection` | Recognising the release, and importing a made-up CD (an InstallShield 5 cabinet and its `RESOURCE` folder), an install, and both side by side |

### The basic engine test

`surfacethunder.engine` (`tests/engines/surfacethunder/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
Not yet.

### What the automated checks don't cover

<!-- What only a person playing can check. -->
The hosted program has no automated test yet: it needs the game's files,
so it will be the game-files test's.

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->
1. Start it: the Meyer/Glass logo and the opening movie play, with
   their sound; Escape skips them.
2. The main menu answers the mouse; its music plays.
3. Classic Battleship, Single / Hotseat, OK: the board, and placing the
   ships (the "?" button places them at random, the check button
   starts the battle).
4. A shot at the target grid lands as a hit or a miss, and the computer
   fires back; ships sink.
5. When one fleet is lost, the results; Yes starts a new game at the
   ship-placement board, No goes back to Classic's first menu.
6. Hotseat (player 2 set to Human): both place their ships, then take
   turns, player 2 firing at the lower grid; play to a win.
7. Escape in the battle pauses; Exit To Menu goes back to Classic's
   first menu, Resume Game back to the battle.
8. Exit from the main menu returns to the launcher.
9. With no `DisplaySettings.ini` in the save folder, the game picks
   Direct3D 6 (`Type = 2`): the sea is textured and its water scrolls,
   the ships are lit and textured. With `Type = 1` it draws with its own
   software renderer.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.0 | Linux | `reluva-tool import` from a copy of the CD: the 15 installed files byte for byte as setup installed them, and the `RESOURCE` archives |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run` on the import: the intro movies, Escape skipping them, the main menu, and Classic's menus to the ship-placement board, by clicks at set frames; the frames looked at ([running.md](systems/running.md)) |
| December 2026 | English 1.0 | Linux, a virtual display | The engine started from a target: the intro in the window, Escape skipping it, a click on Classic Battleship opening its menu; not listened to |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run`: Classic against the computer played to its end (lost, the results shown), Yes to a new game's board, No and the pause menu's Exit To Menu each back to Classic's first menu; F6 doing nothing ([running.md](systems/running.md#how-far-it-gets)) |
| December 2026 | English 1.0 | Linux, a virtual display | The engine: Classic's menus to the battle, a shot answered, Escape pausing |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run -fixed-clock`: Hotseat and a game against the computer each played to "Player 1 wins!", player 1 firing at the fleet an earlier run of the same clock showed |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run -fixed-clock` with a new save folder: the game picking Direct3D 6, and a game against the computer in it played to its end ("Player 2 wins!", the results); with `Type = 1`, the software renderer still |
| December 2026 | English 1.0 | Linux, a virtual display | The engine in Direct3D 6: Classic's menus to the battle, a shot answered, Escape pausing |

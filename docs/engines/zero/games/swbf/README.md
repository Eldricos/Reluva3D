# Star Wars Battlefront

Game id `swbf`, on the [Zero engine](../../README.md). Its own code is in
`src/engines/zero/swbf/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English 1.0, Windows, three CDs (LucasArts, 2004) | `GameData/Battlefront.exe`, 5,128,192 bytes, by its start's MD5, with `mission.lvl` there | The release these pages were worked out from |
| Any other | `GameData/Battlefront.exe` and `mission.lvl` | "Unknown release": added, but none has been tried |

## Where it stands

It can't be played yet: started, it shows an empty screen. It's
recognised, imported from its CDs, and its files checked. Their container
is read, and nearly all its classes' properties are named. The plan is in [PLAN.md](PLAN.md).

## Using it

Add the installed game's folder (the one with `LaunchBF.exe` and
`GameData`) in the launcher, or import the game from its three CDs: a
folder with their images or copies of all three, or the first CD, then
*Add CD...* for each other. `reluva-tool import <folder> <destination>`
does the same. It takes 2.7 GB.

*Verify Game Files* compares every data file with the original's. A copy
that lacks any of them isn't added, and the launcher says which.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [formats/files.md](formats/files.md) | What the CDs and the install hold |
| [formats/ucfb.md](formats/ucfb.md) | The container nearly every file is, its chunks and hashed names |
| [formats/classes.md](formats/classes.md) | Soldiers, weapons, shots, explosions and props, as lists of properties |
| [formats/scripts.md](formats/scripts.md) | The menus' and missions' scripts |
| [formats/textures.md](formats/textures.md) | Pictures |
| [formats/sounds.md](formats/sounds.md) | Sample banks and streams |
| [formats/movies.md](formats/movies.md) | The films' file |
| [PLAN.md](PLAN.md) | The plan, its phases and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Chunk:** a tagged, sized piece of a [`ucfb` file](formats/ucfb.md).
- **Class:** a kind of thing in a battle, a base class's name and its own
  properties ([classes.md](formats/classes.md)).
- **Side:** a faction's units, vehicles and weapons, a file each in
  `SIDE/`.

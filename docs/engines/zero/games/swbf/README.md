# Star Wars Battlefront

Game id `swbf`, on the [Zero engine](../../README.md). It has no code of
its own yet.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English 1.0, Windows, three CDs (LucasArts, 2004) | Nothing yet | The release these pages were worked out from |

## Where it stands

Not recognised or played yet. Its files' container is read, and nearly all
its classes' properties are named. The plan is in [PLAN.md](PLAN.md).

## Using it

It can't be added to the launcher yet.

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

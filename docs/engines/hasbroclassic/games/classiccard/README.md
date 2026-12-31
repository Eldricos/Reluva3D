# Parker Brothers Classic Card Games

Nine card games against the computer or other people: Gin Rummy, Free
Parking, Spades, Rack-O, Hearts, Rook, Cribbage, Mille Bornes and
Solitaire. It was made by Random Games Inc. and published by Hasbro
Interactive in 1999. Game id `classiccard`, on the
[Hasbro Classic Games engine](../../README.md). Its code is in
`src/engines/hasbroclassic/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows CD (`ClassicCard.exe` linked 9 March 1999) | Not yet | Its files listed ([research/files.md](research/files.md)), its program tried in the x86 emulator ([research/trial.md](research/trial.md)) |

## Where it stands

The engine doesn't recognise or run it yet. What's known so far comes from
the CD, an install of it, and a trial of its program outside Reluva: the
menus and all nine games start in the x86 emulator, once a few things it
lacks are filled in. The plan is in [PLAN.md](PLAN.md).

## Using it

Nothing can be played yet.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The phases of the work, and the decisions taken |
| [formats/obj.md](formats/obj.md) | The pictures (`.obj`, `.spr`) |
| [formats/col.md](formats/col.md) | The palette (`Classic.col`) |
| [formats/ds.md](formats/ds.md) | The sound effects (`classic.ds`) |
| [formats/mnu.md](formats/mnu.md) | The menus (`ClassicCard.mnu` and its `.inc` files) |
| [research/](research/README.md) | Working notes: the CD's files, the program, and its trial in the emulator |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Character:** the picture and voice a player takes, one of ten: Garbonzo,
  Loddy Doe, Jeckyl and Clyde, Guy Spy, Mary Lynd, Suzie Little, Gunney, El
  Rosso, Cleatus and the King of Clubs.
- **Variation:** another set of rules for a game, chosen before playing:
  Rook, Rack-O and Solitaire have them.
- **Hot Seat:** several people playing in turn at one computer.
- **Core:** see the engine's [Terms](../../README.md#terms).

# The Hasbro Classic Games engine

The engine is for the two collections Random Games made for Hasbro
Interactive in 1999, for Windows: Parker Brothers' card games and Milton
Bradley's board games. It's meant for that family of games, starting with
the cards. Its id is `hasbroclassic`, in `src/engines/hasbroclassic/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Parker Brothers Classic Card Games](games/classiccard/README.md) | `classiccard` | Hasbro Interactive, 1999 | Windows | | Not yet recognised |
| Milton Bradley Classic Board Games | `classicboard` | Hasbro Interactive, 1999 | Windows | | Not yet recognised; no copy of it looked at yet |

The two share a program: the card games' `ClassicCard.exe` holds the board
games' code as well, and a flag in it picks which of the two it is
([games/classiccard/research/program.md](games/classiccard/research/program.md#one-of-two-games)).
The ids are the two programs' own names, `ClassicCard.exe` and
`ClassicBoard.exe`.

## Where it stands

Just started, from the template: it recognises nothing yet, and shows an
empty screen. The plan, and what's next, is in
[games/classiccard/PLAN.md](games/classiccard/PLAN.md).

## Using it

Nothing can be played yet. Each game's page will say how to add it and
play it:
[Parker Brothers Classic Card Games](games/classiccard/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its family of games |
| [games/](games/) | A folder per game: [Parker Brothers Classic Card Games](games/classiccard/README.md) |

Every page is in the folder of the game it was worked out from. It moves
up to this folder once the other game is found to share it. So far
everything comes from the card games.

## Code

| Path | What |
|---|---|
| `hasbroclassic.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool hasbroclassic` commands (`reluva-tool help hasbroclassic` lists them) |

## Tests

- `reluva-tests hasbroclassic` runs its unit tests and its engine test
  (`tests/engines/hasbroclassic/`).
- What they cover, and what to check by hand:
  [games/classiccard/TESTING.md](games/classiccard/TESTING.md).

## Terms

- **Core:** Random Games' own library, under this family's games. The name
  is its folder in the program's build paths (`C:\core\`).
- **Ace:** the host, a man in a yellow suit and hat, whose movies open the
  games and teach each one.
